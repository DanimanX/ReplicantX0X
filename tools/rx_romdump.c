/*
 * ReplicantX0X - headless tools
 * rx_romdump : export the 6-bit cymbal/hat ROMs as Intel-HEX-free plain
 * "$readmemh" files and Quartus .mif files, ready to initialise block RAM
 * on the Replicant Card (Cyclone V).
 *
 *   rx_romdump OUTDIR
 *
 * Copyright (c) 2026 Daniel Rojas Grasset (DanimanX) - MIT License
 */
#include "../core/rx_drums.h"
#include <stdio.h>

static int dump(const char* dir, const char* name, int which)
{
    char path[512];
    int len, i;
    const int8_t* rom = rx_drums_rom(which, &len);
    FILE* f;

    snprintf(path, sizeof(path), "%s/%s.hex", dir, name);
    f = fopen(path, "w");
    if (!f) return 0;
    for (i = 0; i < len; ++i)
        fprintf(f, "%02X\n", (unsigned)(rom[i] & 0x3F)); /* 6-bit two's complement */
    fclose(f);

    snprintf(path, sizeof(path), "%s/%s.mif", dir, name);
    f = fopen(path, "w");
    if (!f) return 0;
    fprintf(f, "-- ReplicantX0X %s ROM, 6-bit two's complement, %d Hz\n", name, RX_ROM_RATE);
    fprintf(f, "WIDTH=6;\nDEPTH=%d;\nADDRESS_RADIX=HEX;\nDATA_RADIX=HEX;\nCONTENT BEGIN\n", len);
    for (i = 0; i < len; ++i)
        fprintf(f, "  %X : %02X;\n", i, (unsigned)(rom[i] & 0x3F));
    fprintf(f, "END;\n");
    fclose(f);
    printf("wrote %s/%s.{hex,mif} (%d words)\n", dir, name, len);
    return 1;
}

int main(int argc, char** argv)
{
    const char* dir = argc > 1 ? argv[1] : ".";
    rx_drums_build_rom();
    return (dump(dir, "rom_ch", RX_CH) && dump(dir, "rom_oh", RX_OH) &&
            dump(dir, "rom_cc", RX_CC) && dump(dir, "rom_rc", RX_RC)) ? 0 : 1;
}
