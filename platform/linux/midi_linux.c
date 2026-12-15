/*
 * ReplicantX0X - Linux/SDL2 front-end
 * Copyright (c) 2026 Daniel Rojas Grasset (DanimanX) - MIT License
 */
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include "midi_linux.h"
#include "../../core/rx_midi.h"

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

typedef struct {
    int  used;
    int  fd;
    int  can_write;
    int  card, dev;
    char path[32];
    char name[48];
    rx_midi_parser parser;
} port_t;

typedef struct {
    double  due;
    rx_event ev;
} pending_t;

#define MAX_PENDING_OUT 1024

static rx_engine*      eng;
static pthread_t       thr;
static volatile int    running;
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static port_t          ports[RX_MIDI_MAX_PORTS];
static pending_t       pend[MAX_PENDING_OUT];
static int             pend_n;
static volatile double blk_time = 0.0, blk_sr = 48000.0;

static double now_sec(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec + (double)ts.tv_nsec * 1e-9;
}

void midi_linux_block_start(double time_sec, double sample_rate)
{
    blk_time = time_sec;
    blk_sr = sample_rate;
}

static void card_name(int card, int dev, char* out, size_t n)
{
    char p[64], buf[64];
    FILE* f;
    snprintf(p, sizeof(p), "/proc/asound/card%d/id", card);
    f = fopen(p, "r");
    if (f && fgets(buf, sizeof(buf), f)) {
        buf[strcspn(buf, "\r\n")] = 0;
        if (dev > 0)
            snprintf(out, n, "%s:%d", buf, dev);
        else
            snprintf(out, n, "%s", buf);
    } else {
        snprintf(out, n, "MIDI %d:%d", card, dev);
    }
    if (f)
        fclose(f);
}

static void close_port(port_t* p)
{
    if (p->used) {
        fprintf(stderr, "midi: disconnected %s (%s)\n", p->name, p->path);
        close(p->fd);
    }
    p->used = 0;
}

static void rescan(void)
{
    DIR* d = opendir("/dev/snd");
    struct dirent* de;
    int i;

    if (!d)
        return;
    while ((de = readdir(d)) != NULL) {
        int card, dev, found = 0, slot = -1, fd, wr = 1;
        char path[32];
        if (sscanf(de->d_name, "midiC%dD%d", &card, &dev) != 2)
            continue;
        snprintf(path, sizeof(path), "/dev/snd/%s", de->d_name);
        for (i = 0; i < RX_MIDI_MAX_PORTS; ++i) {
            if (ports[i].used && !strcmp(ports[i].path, path))
                found = 1;
            if (!ports[i].used && slot < 0)
                slot = i;
        }
        if (found || slot < 0)
            continue;
        fd = open(path, O_RDWR | O_NONBLOCK | O_CLOEXEC);
        if (fd < 0) {
            wr = 0;
            fd = open(path, O_RDONLY | O_NONBLOCK | O_CLOEXEC);
        }
        if (fd < 0)
            continue;
        pthread_mutex_lock(&lock);
        ports[slot].used = 1;
        ports[slot].fd = fd;
        ports[slot].can_write = wr;
        ports[slot].card = card;
        ports[slot].dev = dev;
        snprintf(ports[slot].path, sizeof(ports[slot].path), "%s", path);
        card_name(card, dev, ports[slot].name, sizeof(ports[slot].name));
        rx_midi_parser_init(&ports[slot].parser);
        pthread_mutex_unlock(&lock);
        fprintf(stderr, "midi: connected %s (%s)%s\n", ports[slot].name, path, wr ? "" : " [input only]");
    }
    closedir(d);

    /* drop nodes that disappeared */
    for (i = 0; i < RX_MIDI_MAX_PORTS; ++i) {
        if (ports[i].used && access(ports[i].path, F_OK) != 0) {
            pthread_mutex_lock(&lock);
            close_port(&ports[i]);
            pthread_mutex_unlock(&lock);
        }
    }
}

static void send_event(const rx_event* ev)
{
    int i;
    for (i = 0; i < RX_MIDI_MAX_PORTS; ++i) {
        if (ports[i].used && ports[i].can_write) {
            const ssize_t w = write(ports[i].fd, ev->data, ev->len);
            if (w < 0 && (errno == ENODEV || errno == EIO)) {
                pthread_mutex_lock(&lock);
                close_port(&ports[i]);
                pthread_mutex_unlock(&lock);
            }
        }
    }
}

static void* midi_thread(void* arg)
{
    double last_scan = 0.0;
    (void)arg;

    while (running) {
        struct pollfd pfd[RX_MIDI_MAX_PORTS];
        int map[RX_MIDI_MAX_PORTS];
        int n = 0, i, timeout_ms = 2;
        rx_event ev;
        double t = now_sec();

        if (t - last_scan > 1.0) {
            rescan();
            last_scan = t;
        }

        /* collect output from the engine, timestamped against its block */
        while (rx_ring_pop(&eng->midi_out, &ev)) {
            const int frame = ev.reserved[0] | (ev.reserved[1] << 8);
            if (pend_n < MAX_PENDING_OUT) {
                pend[pend_n].due = blk_time + (double)frame / blk_sr;
                pend[pend_n].ev = ev;
                pend_n++;
            }
        }

        /* send what is due (queue is in time order) */
        t = now_sec();
        {
            int k = 0;
            while (k < pend_n && pend[k].due <= t + 0.0005) {
                send_event(&pend[k].ev);
                k++;
            }
            if (k > 0) {
                memmove(pend, pend + k, sizeof(pending_t) * (size_t)(pend_n - k));
                pend_n -= k;
            }
            if (pend_n > 0) {
                const double wait = (pend[0].due - t) * 1000.0;
                timeout_ms = wait < 1.0 ? 0 : (wait > 2.0 ? 2 : 1);
            }
        }

        for (i = 0; i < RX_MIDI_MAX_PORTS; ++i) {
            if (ports[i].used) {
                pfd[n].fd = ports[i].fd;
                pfd[n].events = POLLIN;
                pfd[n].revents = 0;
                map[n] = i;
                n++;
            }
        }

        if (n == 0) {
            struct timespec ts = { 0, (long)(timeout_ms ? timeout_ms : 1) * 1000000L };
            nanosleep(&ts, NULL);
            continue;
        }

        if (poll(pfd, (nfds_t)n, timeout_ms) <= 0)
            continue;

        for (i = 0; i < n; ++i) {
            port_t* p = &ports[map[i]];
            if (pfd[i].revents & (POLLERR | POLLHUP | POLLNVAL)) {
                pthread_mutex_lock(&lock);
                close_port(p);
                pthread_mutex_unlock(&lock);
                continue;
            }
            if (pfd[i].revents & POLLIN) {
                uint8_t buf[256], msg[3];
                const ssize_t r = read(p->fd, buf, sizeof(buf));
                ssize_t k;
                if (r < 0 && (errno == ENODEV || errno == EIO)) {
                    pthread_mutex_lock(&lock);
                    close_port(p);
                    pthread_mutex_unlock(&lock);
                    continue;
                }
                for (k = 0; k < r; ++k) {
                    const int len = rx_midi_parse(&p->parser, buf[k], msg);
                    if (len > 0) {
                        if (msg[0] == 0xFE)
                            continue; /* active sensing */
                        rx_ring_push3(&eng->midi_in, RX_SRC_MIDI, msg[0], msg[1], msg[2], len);
                    }
                }
            }
        }
    }
    return NULL;
}

int midi_linux_start(rx_engine* e)
{
    eng = e;
    memset(ports, 0, sizeof(ports));
    pend_n = 0;
    running = 1;
    if (pthread_create(&thr, NULL, midi_thread, NULL) != 0) {
        running = 0;
        return 0;
    }
    return 1;
}

void midi_linux_stop(void)
{
    int i;
    if (!running)
        return;
    running = 0;
    pthread_join(thr, NULL);
    for (i = 0; i < RX_MIDI_MAX_PORTS; ++i)
        close_port(&ports[i]);
}

int midi_linux_ports(rx_midi_port_info* out, int max)
{
    int i, n = 0;
    pthread_mutex_lock(&lock);
    for (i = 0; i < RX_MIDI_MAX_PORTS && n < max; ++i) {
        if (ports[i].used) {
            snprintf(out[n].name, sizeof(out[n].name), "%s", ports[i].name);
            snprintf(out[n].path, sizeof(out[n].path), "%s", ports[i].path);
            out[n].in_ok = 1;
            out[n].out_ok = ports[i].can_write;
            n++;
        }
    }
    pthread_mutex_unlock(&lock);
    return n;
}
