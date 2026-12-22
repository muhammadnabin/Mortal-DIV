// ============================================================
//  Mortal TV-B-Gone — Mark 1.0.0
//  Built by Nabin · Created by Muhammad Nabin (The Tech Mortal)
//  Fully verified — compile pass · 1,630 entries verified · Mark 1.0.0
//  https://github.com/muhammadnabin/Mortal-TV-B-Gone
// ============================================================
// Mortal TV-B-Gone — all-in-one TV power on/off IR code database (single header)
// Portable: ESP32 / ESP8266 / Arduino / ESP-IDF. No project dependency.
// Not hardware-tested yet. Sweep with ~200-250 ms gap, cancellable,
// stop as soon as the TV reacts (a repeated toggle can turn it back on).
//
// Licence / attribution:
//   Part 1 derived from Mitch Altman / Limor Fried TV-B-Gone WORLDcodes,
//     via Bruce firmware WORLD_IR_CODES.h (AGPL-3.0 — keep attribution and
//     licence obligations if redistributed).
//   Parts 2 and 5: Flipper-IRDB / Flipper universal library (CC0 / GPL-3.0
//     for the Flipper firmware assets; see README).
//   Part 3: probonopd/irdb (see README for licence terms).
//   Part 4: Logitech Harmony IR archive (CC0), LIRC remotes database,
//     SmartIR codes, irplus codes (see README for per-source licence).
// Full source list, counts and usage: see README.md in the repository.
//
// Usage:
//   #include "mortal_tv_b_gone.h"
//   Part 1: decode kTvbgWorldCodes[i] (bitcompression indices into
//     times[], 10 us units) / kTvbgWorldRawCodes[i] (times[] in us) into a
//     raw buffer, then sendRaw(buf, len, code->timer_val) // timer_val=kHz
//   Part 2/5 parsed: switch on protocol, call matching sender
//     (NEC/NECext/Samsung32/RC5/RC6/SIRC/Kaseikyo/RCA/Pioneer/NEC42).
//   Part 2 raw + Part 4 raw: sendRaw(data, len, khz).
//   Part 3: protocol/device/subdevice/function — render via MakeHex/IRP
//     definitions or map to your sender library.
#pragma once
#ifndef TVBGONE_ALL_IN_ONE_H
#define TVBGONE_ALL_IN_ONE_H
#include <cstdint>
#ifndef TVBG_PROGMEM
#define TVBG_PROGMEM
#endif
// On ESP32/ESP8266 plain const data already lives in flash (PROGMEM-friendly);
// on AVR define TVBG_PROGMEM as PROGMEM before including and read with pgm_read_*.

// ================= Part 1: Bruce/Mitch world codes (AGPL-3.0) =================

// Makes the codes more readable
#define freq_to_timerval(x) (x / 1000)

// Standard compressed code entry for parsed protocols
struct IrCode {
    uint8_t timer_val;
    uint8_t numpairs;
    uint8_t bitcompression;
    uint16_t const *times;
    uint8_t const *codes;
};

// Raw IR code entry with 32-bit timing values (for values > 65535)
struct RawIrCode {
    uint8_t timer_val;
    uint8_t numpairs;
    uint8_t bitcompression;
    uint32_t const *times;
    uint8_t const *codes;
};

static const uint16_t code_na000Times[] = {
    60,
    60,
    60,
    2700,
    120,
    60,
    240,
    60,
};
static const uint8_t code_na000Codes[] = {
    0xE2,
    0x20,
    0x80,
    0x78,
    0x88,
    0x20,
    0x10,
};
static const struct IrCode code_na000Code = {
    freq_to_timerval(38400),
    26, // # of pairs
    2,  // # of bits per index
    code_na000Times,
    code_na000Codes
};

static const uint16_t code_na001Times[] = {
    50,
    100,
    50,
    200,
    50,
    800,
    400,
    400,
};
static const uint8_t code_na001Codes[] = {
    0xD5,
    0x41,
    0x11,
    0x00,
    0x14,
    0x44,
    0x6D,
    0x54,
    0x11,
    0x10,
    0x01,
    0x44,
    0x45,
};
static const struct IrCode code_na001Code = {
    freq_to_timerval(57143),
    52, // # of pairs
    2,  // # of bits per index
    code_na001Times,
    code_na001Codes
};

static const uint16_t code_na002Times[] = {
    42,
    46,
    42,
    133,
    42,
    7519,
    347,
    176,
    347,
    177,
};
static const uint8_t code_na002Codes[] = {
    0x60, 0x80, 0x00, 0x00, 0x00, 0x08, 0x00, 0x00, 0x00, 0x20, 0x00, 0x00, 0x04,
    0x12, 0x48, 0x04, 0x12, 0x48, 0x2A, 0x02, 0x00, 0x00, 0x00, 0x00, 0x20, 0x00,
    0x00, 0x00, 0x80, 0x00, 0x00, 0x10, 0x49, 0x20, 0x10, 0x49, 0x20, 0x80,
};
static const struct IrCode code_na002Code = {
    freq_to_timerval(37037),
    100, // # of pairs
    3,   // # of bits per index
    code_na002Times,
    code_na002Codes
};

static const uint16_t code_na003Times[] = {
    26,
    185,
    27,
    80,
    27,
    185,
    27,
    4549,
};
static const uint8_t code_na003Codes[] = {
    0x15,
    0x5A,
    0x65,
    0x67,
    0x95,
    0x65,
    0x9A,
    0x9B,
    0x95,
    0x5A,
    0x65,
    0x67,
    0x95,
    0x65,
    0x9A,
    0x99,
};
static const struct IrCode code_na003Code = {
    freq_to_timerval(38610),
    64, // # of pairs
    2,  // # of bits per index
    code_na003Times,
    code_na003Codes
};

static const uint16_t code_na004Times[] = {
    55,
    57,
    55,
    170,
    55,
    3949,
    55,
    9623,
    56,
    0,
    898,
    453,
    900,
    226,
};
static const uint8_t code_na004Codes[] = {
    0xA0,
    0x00,
    0x01,
    0x04,
    0x92,
    0x48,
    0x20,
    0x80,
    0x40,
    0x04,
    0x12,
    0x09,
    0x2B,
    0x3D,
    0x00,
};
static const struct IrCode code_na004Code = {
    freq_to_timerval(38610),
    38, // # of pairs
    3,  // # of bits per index
    code_na004Times,
    code_na004Codes
};

static const uint16_t code_na005Times[] = {
    88,
    90,
    88,
    91,
    88,
    181,
    88,
    8976,
    177,
    91,
};
static const uint8_t code_na005Codes[] = {
    0x10,
    0x92,
    0x49,
    0x46,
    0x33,
    0x09,
    0x24,
    0x94,
    0x60,
};
static const struct IrCode code_na005Code = {
    freq_to_timerval(35714),
    24, // # of pairs
    3,  // # of bits per index
    code_na005Times,
    code_na005Codes
};

static const uint16_t code_na006Times[] = {
    50,
    62,
    50,
    172,
    50,
    4541,
    448,
    466,
    450,
    465,
};
static const uint8_t code_na006Codes[] = {
    0x64, 0x90, 0x00, 0x04, 0x90, 0x00, 0x00, 0x80, 0x00, 0x04, 0x12, 0x49, 0x2A,
    0x12, 0x40, 0x00, 0x12, 0x40, 0x00, 0x02, 0x00, 0x00, 0x10, 0x49, 0x24, 0x90,
};
static const struct IrCode code_na006Code = {
    freq_to_timerval(38462),
    68, // # of pairs
    3,  // # of bits per index
    code_na006Times,
    code_na006Codes
};

static const uint16_t code_na007Times[] = {
    49,
    49,
    49,
    50,
    49,
    410,
    49,
    510,
    49,
    12107,
};
static const uint8_t code_na007Codes[] = {
    0x09,
    0x94,
    0x53,
    0x29,
    0x94,
    0xD9,
    0x85,
    0x32,
    0x8A,
    0x65,
    0x32,
    0x9B,
    0x20,
};
static const struct IrCode code_na007Code = {
    freq_to_timerval(39216),
    34, // # of pairs
    3,  // # of bits per index
    code_na007Times,
    code_na007Codes
};

static const uint16_t code_na008Times[] = {
    56,
    58,
    56,
    170,
    56,
    4011,
    898,
    450,
    900,
    449,
};
static const uint8_t code_na008Codes[] = {
    0x64, 0x00, 0x49, 0x00, 0x92, 0x00, 0x20, 0x82, 0x01, 0x04, 0x10, 0x48, 0x2A,
    0x10, 0x01, 0x24, 0x02, 0x48, 0x00, 0x82, 0x08, 0x04, 0x10, 0x41, 0x20, 0x90,
};
static const struct IrCode code_na008Code = {
    freq_to_timerval(38462),
    68, // # of pairs
    3,  // # of bits per index
    code_na008Times,
    code_na008Codes
};

static const uint16_t code_na009Times[] = {
    53,
    56,
    53,
    171,
    53,
    3950,
    53,
    9599,
    898,
    451,
    900,
    226,
};
static const uint8_t code_na009Codes[] = {
    0x84,
    0x90,
    0x00,
    0x20,
    0x80,
    0x08,
    0x00,
    0x00,
    0x09,
    0x24,
    0x92,
    0x40,
    0x0A,
    0xBA,
    0x40,
};
static const struct IrCode code_na009Code = {
    freq_to_timerval(38462),
    38, // # of pairs
    3,  // # of bits per index
    code_na009Times,
    code_na009Codes
};

static const uint16_t code_na010Times[] = {
    51,
    55,
    51,
    158,
    51,
    2286,
    841,
    419,
};
static const uint8_t code_na010Codes[] = {
    0xD4,
    0x00,
    0x15,
    0x10,
    0x25,
    0x00,
    0x05,
    0x44,
    0x09,
    0x40,
    0x01,
    0x51,
    0x01,
};
static const struct IrCode code_na010Code = {
    freq_to_timerval(38462),
    52, // # of pairs
    2,  // # of bits per index
    code_na010Times,
    code_na010Codes
};

static const uint16_t code_na011Times[] = {
    55,
    55,
    55,
    172,
    55,
    4039,
    55,
    9348,
    56,
    0,
    884,
    442,
    885,
    225,
};
static const uint8_t code_na011Codes[] = {
    0xA0,
    0x00,
    0x41,
    0x04,
    0x92,
    0x08,
    0x24,
    0x90,
    0x40,
    0x00,
    0x02,
    0x09,
    0x2B,
    0x3D,
    0x00,
};
static const struct IrCode code_na011Code = {
    freq_to_timerval(38462),
    38, // # of pairs
    3,  // # of bits per index
    code_na011Times,
    code_na011Codes
};

static const uint16_t code_na012Times[] = {
    81,
    87,
    81,
    254,
    81,
    3280,
    331,
    336,
    331,
    337,
};
static const uint8_t code_na012Codes[] = {
    0x64, 0x12, 0x08, 0x24, 0x00, 0x08, 0x20, 0x10, 0x09, 0x2A,
    0x10, 0x48, 0x20, 0x90, 0x00, 0x20, 0x80, 0x40, 0x24, 0x90,
};
static const struct IrCode code_na012Code = {
    freq_to_timerval(38462),
    52, // # of pairs
    3,  // # of bits per index
    code_na012Times,
    code_na012Codes
};

static const uint16_t code_na013Times[] = {
    53,
    55,
    53,
    167,
    53,
    2304,
    53,
    9369,
    893,
    448,
    895,
    447,
};
static const uint8_t code_na013Codes[] = {
    0x80,
    0x12,
    0x40,
    0x04,
    0x00,
    0x09,
    0x00,
    0x12,
    0x41,
    0x24,
    0x82,
    0x01,
    0x00,
    0x10,
    0x48,
    0x24,
    0xAA,
    0xE8,
};
static const struct IrCode code_na013Code = {
    freq_to_timerval(38462),
    48, // # of pairs
    3,  // # of bits per index
    code_na013Times,
    code_na013Codes
};

static const uint8_t code_na014Codes[] = {
    0xA0,
    0x00,
    0x09,
    0x04,
    0x92,
    0x40,
    0x24,
    0x80,
    0x00,
    0x00,
    0x12,
    0x49,
    0x2B,
    0x3D,
    0x00,
};
static const struct IrCode code_na014Code = {
    freq_to_timerval(38462),
    38, // # of pairs
    3,  // # of bits per index
    code_na004Times,
    code_na014Codes
};

static const uint8_t code_na015Codes[] = {
    0xA0,
    0x80,
    0x01,
    0x04,
    0x12,
    0x48,
    0x24,
    0x00,
    0x00,
    0x00,
    0x92,
    0x49,
    0x2B,
    0x3D,
    0x00,
};
static const struct IrCode code_na015Code = {
    freq_to_timerval(38462),
    38, // # of pairs
    3,  // # of bits per index
    code_na004Times,
    code_na015Codes
};

static const uint16_t code_na016Times[] = {
    28,
    90,
    28,
    211,
    28,
    2507,
};
static const uint8_t code_na016Codes[] = {
    0x54,
    0x04,
    0x10,
    0x00,
    0x95,
    0x01,
    0x04,
    0x00,
    0x10,
};
static const struct IrCode code_na016Code = {
    freq_to_timerval(34483),
    34, // # of pairs
    2,  // # of bits per index
    code_na016Times,
    code_na016Codes
};

static const uint16_t code_na017Times[] = {
    56,
    57,
    56,
    175,
    56,
    4150,
    56,
    9499,
    898,
    227,
    898,
    449,
};
static const uint8_t code_na017Codes[] = {
    0xA0,
    0x02,
    0x48,
    0x04,
    0x90,
    0x01,
    0x20,
    0x80,
    0x40,
    0x04,
    0x12,
    0x09,
    0x2A,
    0x38,
    0x00,
};
static const struct IrCode code_na017Code = {
    freq_to_timerval(40000),
    38, // # of pairs
    3,  // # of bits per index
    code_na017Times,
    code_na017Codes
};

static const uint16_t code_na018Times[] = {
    51,
    55,
    51,
    161,
    51,
    2566,
    849,
    429,
    849,
    430,
};
static const uint8_t code_na018Codes[] = {
    0x60, 0x82, 0x08, 0x24, 0x10, 0x41, 0x00, 0x12, 0x40, 0x04, 0x80, 0x09, 0x2A, 0x02, 0x08, 0x20, 0x90,
    0x41, 0x04, 0x00, 0x49, 0x00, 0x12, 0x00, 0x24, 0xA8, 0x08, 0x20, 0x82, 0x41, 0x04, 0x10, 0x01, 0x24,
    0x00, 0x48, 0x00, 0x92, 0xA0, 0x20, 0x82, 0x09, 0x04, 0x10, 0x40, 0x04, 0x90, 0x01, 0x20, 0x02, 0x48,
};
static const struct IrCode code_na018Code = {
    freq_to_timerval(38462),
    136, // # of pairs
    3,   // # of bits per index
    code_na018Times,
    code_na018Codes
};

static const uint16_t code_na019Times[] = {
    40,
    42,
    40,
    124,
    40,
    4601,
    325,
    163,
    326,
    163,
};
static const uint8_t code_na019Codes[] = {
    0x60, 0x10, 0x40, 0x04, 0x80, 0x09, 0x00, 0x00, 0x00, 0x00, 0x10, 0x00, 0x20,
    0x10, 0x00, 0x20, 0x80, 0x00, 0x0A, 0x00, 0x41, 0x00, 0x12, 0x00, 0x24, 0x00,
    0x00, 0x00, 0x00, 0x40, 0x00, 0x80, 0x40, 0x00, 0x82, 0x00, 0x00, 0x00,
};
static const struct IrCode code_na019Code = {
    freq_to_timerval(38462),
    100, // # of pairs
    3,   // # of bits per index
    code_na019Times,
    code_na019Codes
};

static const uint16_t code_na020Times[] = {
    60,
    55,
    60,
    163,
    60,
    4099,
    60,
    9698,
    61,
    0,
    898,
    461,
    900,
    230,
};
static const uint8_t code_na020Codes[] = {
    0xA0,
    0x10,
    0x00,
    0x04,
    0x82,
    0x49,
    0x20,
    0x02,
    0x00,
    0x04,
    0x90,
    0x49,
    0x2B,
    0x3D,
    0x00,
};
static const struct IrCode code_na020Code = {
    freq_to_timerval(38462),
    38, // # of pairs
    3,  // # of bits per index
    code_na020Times,
    code_na020Codes
};

static const uint16_t code_na021Times[] = {
    48,
    52,
    48,
    160,
    48,
    400,
    48,
    2335,
    799,
    400,
};
static const uint8_t code_na021Codes[] = {
    0x80,
    0x10,
    0x40,
    0x08,
    0x82,
    0x08,
    0x01,
    0xC0,
    0x08,
    0x20,
    0x04,
    0x41,
    0x04,
    0x00,
    0x00,
};
static const struct IrCode code_na021Code = {
    freq_to_timerval(38462),
    38, // # of pairs
    3,  // # of bits per index
    code_na021Times,
    code_na021Codes
};

static const uint16_t code_na022Times[] = {
    53,
    60,
    53,
    175,
    53,
    4463,
    53,
    9453,
    892,
    450,
    895,
    225,
};
static const uint8_t code_na022Codes[] = {
    0x80,
    0x02,
    0x40,
    0x00,
    0x02,
    0x40,
    0x00,
    0x00,
    0x01,
    0x24,
    0x92,
    0x48,
    0x0A,
    0xBA,
    0x00,
};
static const struct IrCode code_na022Code = {
    freq_to_timerval(38462),
    38, // # of pairs
    3,  // # of bits per index
    code_na022Times,
    code_na022Codes
};

static const uint16_t code_na023Times[] = {
    48,
    52,
    48,
    409,
    48,
    504,
    48,
    10461,
};
static const uint8_t code_na023Codes[] = {
    0xA1,
    0x18,
    0x61,
    0xA1,
    0x18,
    0x7A,
    0x11,
    0x86,
    0x1A,
    0x11,
    0x86,
};
static const struct IrCode code_na023Code = {
    freq_to_timerval(40000),
    44, // # of pairs
    2,  // # of bits per index
    code_na023Times,
    code_na023Codes
};

static const uint16_t code_na024Times[] = {
    58,
    60,
    58,
    2569,
    118,
    60,
    237,
    60,
    238,
    60,
};
static const uint8_t code_na024Codes[] = {
    0x69,
    0x24,
    0x10,
    0x40,
    0x03,
    0x12,
    0x48,
    0x20,
    0x80,
    0x00,
};
static const struct IrCode code_na024Code = {
    freq_to_timerval(38462),
    26, // # of pairs
    3,  // # of bits per index
    code_na024Times,
    code_na024Codes
};

static const uint16_t code_na025Times[] = {
    84,
    90,
    84,
    264,
    84,
    3470,
    346,
    350,
    347,
    350,
};
static const uint8_t code_na025Codes[] = {
    0x64, 0x92, 0x49, 0x00, 0x00, 0x00, 0x00, 0x02, 0x49, 0x2A,
    0x12, 0x49, 0x24, 0x00, 0x00, 0x00, 0x00, 0x09, 0x24, 0x90,
};
static const struct IrCode code_na025Code = {
    freq_to_timerval(38462),
    52, // # of pairs
    3,  // # of bits per index
    code_na025Times,
    code_na025Codes
};

static const uint16_t code_na026Times[] = {
    49,
    49,
    49,
    50,
    49,
    410,
    49,
    510,
    49,
    12582,
};
static const uint8_t code_na026Codes[] = {
    0x09,
    0x94,
    0x53,
    0x65,
    0x32,
    0x99,
    0x85,
    0x32,
    0x8A,
    0x6C,
    0xA6,
    0x53,
    0x20,
};
static const struct IrCode code_na026Code = {
    freq_to_timerval(39216),
    34, // # of pairs
    3,  // # of bits per index
    code_na026Times,
    code_na026Codes
};

static const uint8_t code_na027Codes[] = {
    0xC5,
    0x41,
    0x11,
    0x10,
    0x14,
    0x44,
    0x6C,
    0x54,
    0x11,
    0x11,
    0x01,
    0x44,
    0x44,
};
static const struct IrCode code_na027Code = {
    freq_to_timerval(57143),
    52, // # of pairs
    2,  // # of bits per index
    code_na001Times,
    code_na027Codes
};

static const uint16_t code_na028Times[] = {
    118,
    121,
    118,
    271,
    118,
    4750,
    258,
    271,
};
static const uint8_t code_na028Codes[] = {
    0xC4,
    0x45,
    0x14,
    0x04,
    0x6C,
    0x44,
    0x51,
    0x40,
    0x44,
};
static const struct IrCode code_na028Code = {
    freq_to_timerval(38610),
    36, // # of pairs
    2,  // # of bits per index
    code_na028Times,
    code_na028Codes
};

static const uint16_t code_na029Times[] = {
    88,
    90,
    88,
    91,
    88,
    181,
    177,
    91,
    177,
    8976,
};
static const uint8_t code_na029Codes[] = {
    0x0C,
    0x92,
    0x53,
    0x46,
    0x16,
    0x49,
    0x29,
    0xA2,
    0xC0,
};
static const struct IrCode code_na029Code = {
    freq_to_timerval(35842),
    22, // # of pairs
    3,  // # of bits per index
    code_na029Times,
    code_na029Codes
};

static const uint8_t code_na030Codes[] = {
    0x80,
    0x00,
    0x41,
    0x04,
    0x12,
    0x08,
    0x20,
    0x00,
    0x00,
    0x04,
    0x92,
    0x49,
    0x2A,
    0xBA,
    0x00,
};
static const struct IrCode code_na030Code = {
    freq_to_timerval(38462),
    38, // # of pairs
    3,  // # of bits per index
    code_na009Times,
    code_na030Codes
};

static const uint16_t code_na031Times[] = {
    88,
    89,
    88,
    90,
    88,
    179,
    88,
    8977,
    177,
    90,
};
static const uint8_t code_na031Codes[] = {
    0x06,
    0x12,
    0x49,
    0x46,
    0x32,
    0x61,
    0x24,
    0x94,
    0x60,
};
static const struct IrCode code_na031Code = {
    freq_to_timerval(35842),
    24, // # of pairs
    3,  // # of bits per index
    code_na031Times,
    code_na031Codes
};

static const uint8_t code_na032Codes[] = {
    0x80,
    0x00,
    0x41,
    0x04,
    0x12,
    0x08,
    0x20,
    0x80,
    0x00,
    0x04,
    0x12,
    0x49,
    0x2A,
    0xBA,
    0x00,
};
static const struct IrCode code_na032Code = {
    freq_to_timerval(38462),
    38, // # of pairs
    3,  // # of bits per index
    code_na009Times,
    code_na032Codes
};

static const uint16_t code_na033Times[] = {
    40,
    43,
    40,
    122,
    40,
    5297,
    334,
    156,
    336,
    155,
};
static const uint8_t code_na033Codes[] = {
    0x60, 0x10, 0x40, 0x04, 0x80, 0x09, 0x00, 0x00, 0x00, 0x00, 0x10, 0x00, 0x20,
    0x82, 0x00, 0x20, 0x00, 0x00, 0x0A, 0x00, 0x41, 0x00, 0x12, 0x00, 0x24, 0x00,
    0x00, 0x00, 0x00, 0x40, 0x00, 0x82, 0x08, 0x00, 0x80, 0x00, 0x00, 0x00,
};
static const struct IrCode code_na033Code = {
    freq_to_timerval(38462),
    100, // # of pairs
    3,   // # of bits per index
    code_na033Times,
    code_na033Codes
};

static const uint8_t code_na034Codes[] = {
    0xA0,
    0x00,
    0x41,
    0x04,
    0x92,
    0x08,
    0x24,
    0x92,
    0x48,
    0x00,
    0x00,
    0x01,
    0x2B,
    0x3D,
    0x00,
};
static const struct IrCode code_na034Code = {
    freq_to_timerval(38462),
    38, // # of pairs
    3,  // # of bits per index
    code_na004Times,
    code_na034Codes
};

static const uint16_t code_na035Times[] = {
    96,
    93,
    97,
    93,
    97,
    287,
    97,
    3431,
};
static const uint8_t code_na035Codes[] = {
    0x16,
    0x66,
    0x5D,
    0x59,
    0x99,
    0x50,
};
static const struct IrCode code_na035Code = {
    freq_to_timerval(41667),
    22, // # of pairs
    2,  // # of bits per index
    code_na035Times,
    code_na035Codes
};

static const uint16_t code_na036Times[] = {
    82,
    581,
    84,
    250,
    84,
    580,
    85,
    0,
};
static const uint8_t code_na036Codes[] = {
    0x15,
    0x9A,
    0x9C,
};
static const struct IrCode code_na036Code = {
    freq_to_timerval(37037),
    11, // # of pairs
    2,  // # of bits per index
    code_na036Times,
    code_na036Codes
};

static const uint16_t code_na037Times[] = {
    39,
    263,
    164,
    163,
    514,
    164,
};
static const uint8_t code_na037Codes[] = {
    0x80,
    0x45,
    0x00,
};
static const struct IrCode code_na037Code = {
    freq_to_timerval(41667),
    11, // # of pairs
    2,  // # of bits per index
    code_na037Times,
    code_na037Codes
};

static const uint8_t code_na038Codes[] = {
    0xA4,
    0x10,
    0x40,
    0x00,
    0x82,
    0x09,
    0x20,
    0x80,
    0x40,
    0x04,
    0x12,
    0x09,
    0x2A,
    0x38,
    0x40,
};
static const struct IrCode code_na038Code = {
    freq_to_timerval(40000),
    38, // # of pairs
    3,  // # of bits per index
    code_na017Times,
    code_na038Codes
};

static const uint16_t code_na039Times[] = {
    113,
    101,
    688,
    2707,
};
static const uint8_t code_na039Codes[] = {
    0x11,
};
static const struct IrCode code_na039Code = {
    freq_to_timerval(40000),
    4, // # of pairs
    2, // # of bits per index
    code_na039Times,
    code_na039Codes
};

static const uint16_t code_na040Times[] = {
    113,
    101,
    113,
    201,
    113,
    2707,
};
static const uint8_t code_na040Codes[] = {
    0x06,
    0x04,
};
static const struct IrCode code_na040Code = {
    freq_to_timerval(40000),
    8, // # of pairs
    2, // # of bits per index
    code_na040Times,
    code_na040Codes
};

static const uint16_t code_na041Times[] = {
    58,
    62,
    58,
    2746,
    117,
    62,
    242,
    62,
};
static const uint8_t code_na041Codes[] = {
    0xE2,
    0x20,
    0x80,
    0x78,
    0x88,
    0x20,
    0x00,
};
static const struct IrCode code_na041Code = {
    freq_to_timerval(76923),
    26, // # of pairs
    2,  // # of bits per index
    code_na041Times,
    code_na041Codes
};

static const uint16_t code_na042Times[] = {
    54,
    65,
    54,
    170,
    54,
    4099,
    54,
    8668,
    899,
    226,
    899,
    421,
};
static const uint8_t code_na042Codes[] = {
    0xA4,
    0x80,
    0x00,
    0x20,
    0x82,
    0x49,
    0x00,
    0x02,
    0x00,
    0x04,
    0x90,
    0x49,
    0x2A,
    0x38,
    0x40,
};
static const struct IrCode code_na042Code = {
    freq_to_timerval(40000),
    38, // # of pairs
    3,  // # of bits per index
    code_na042Times,
    code_na042Codes
};

static const uint16_t code_na043Times[] = {
    43,
    120,
    43,
    121,
    43,
    3491,
    131,
    45,
};
static const uint8_t code_na043Codes[] = {
    0x15,
    0x75,
    0x56,
    0x55,
    0x75,
    0x54,
};
static const struct IrCode code_na043Code = {
    freq_to_timerval(40000),
    24, // # of pairs
    2,  // # of bits per index
    code_na043Times,
    code_na043Codes
};

static const uint16_t code_na044Times[] = {
    51,
    51,
    51,
    160,
    51,
    4096,
    51,
    9513,
    431,
    436,
    883,
    219,
};
static const uint8_t code_na044Codes[] = {
    0x84,
    0x90,
    0x00,
    0x00,
    0x02,
    0x49,
    0x20,
    0x80,
    0x00,
    0x04,
    0x12,
    0x49,
    0x2A,
    0xBA,
    0x40,
};
static const struct IrCode code_na044Code = {
    freq_to_timerval(40000),
    38, // # of pairs
    3,  // # of bits per index
    code_na044Times,
    code_na044Codes
};

static const uint16_t code_na045Times[] = {
    58,
    53,
    58,
    167,
    58,
    4494,
    58,
    9679,
    455,
    449,
    456,
    449,
};
static const uint8_t code_na045Codes[] = {
    0x80,
    0x90,
    0x00,
    0x00,
    0x90,
    0x00,
    0x04,
    0x92,
    0x00,
    0x00,
    0x00,
    0x49,
    0x2A,
    0x97,
    0x48,
};
static const struct IrCode code_na045Code = {
    freq_to_timerval(38462),
    40, // # of pairs
    3,  // # of bits per index
    code_na045Times,
    code_na045Codes
};

static const uint16_t code_na046Times[] = {
    51,
    277,
    52,
    53,
    52,
    105,
    52,
    277,
    52,
    2527,
    52,
    12809,
    103,
    54,
};
static const uint8_t code_na046Codes[] = {
    0x0B,
    0x12,
    0x63,
    0x44,
    0x92,
    0x6B,
    0x44,
    0x92,
    0x50,
};
static const struct IrCode code_na046Code = {
    freq_to_timerval(29412),
    23, // # of pairs
    3,  // # of bits per index
    code_na046Times,
    code_na046Codes
};

static const uint8_t code_na047Codes[] = {
    0xA0,
    0x00,
    0x40,
    0x04,
    0x92,
    0x09,
    0x24,
    0x92,
    0x09,
    0x20,
    0x00,
    0x40,
    0x0A,
    0x38,
    0x00,
};
static const struct IrCode code_na047Code = {
    freq_to_timerval(40000),
    38, // # of pairs
    3,  // # of bits per index
    code_na017Times,
    code_na047Codes
};

static const uint8_t code_na048Codes[] = {
    0x80,
    0x00,
    0x00,
    0x04,
    0x92,
    0x49,
    0x24,
    0x92,
    0x00,
    0x00,
    0x00,
    0x49,
    0x2A,
    0xBA,
    0x00,
};
static const struct IrCode code_na048Code = {
    freq_to_timerval(40000),
    38, // # of pairs
    3,  // # of bits per index
    code_na044Times,
    code_na048Codes
};

static const uint16_t code_na049Times[] = {
    274,
    854,
    274,
    1986,
};
static const uint8_t code_na049Codes[] = {
    0x14,
    0x11,
    0x40,
};
static const struct IrCode code_na049Code = {
    freq_to_timerval(45455),
    11, // # of pairs
    2,  // # of bits per index
    code_na049Times,
    code_na049Codes
};

static const uint16_t code_na050Times[] = {
    80,
    88,
    80,
    254,
    80,
    3750,
    359,
    331,
};
static const uint8_t code_na050Codes[] = {
    0xC0,
    0x00,
    0x01,
    0x55,
    0x55,
    0x52,
    0xC0,
    0x00,
    0x01,
    0x55,
    0x55,
    0x50,
};
static const struct IrCode code_na050Code = {
    freq_to_timerval(55556),
    48, // # of pairs
    2,  // # of bits per index
    code_na050Times,
    code_na050Codes
};

static const uint8_t code_na051Codes[] = {
    0xA0,
    0x10,
    0x01,
    0x24,
    0x82,
    0x48,
    0x00,
    0x02,
    0x40,
    0x04,
    0x90,
    0x09,
    0x2A,
    0x38,
    0x00,
};
static const struct IrCode code_na051Code = {
    freq_to_timerval(40000),
    38, // # of pairs
    3,  // # of bits per index
    code_na017Times,
    code_na051Codes
};

static const uint8_t code_na052Codes[] = {
    0xA4,
    0x90,
    0x48,
    0x00,
    0x02,
    0x01,
    0x20,
    0x80,
    0x40,
    0x04,
    0x12,
    0x09,
    0x2A,
    0x38,
    0x40,
};
static const struct IrCode code_na052Code = {
    freq_to_timerval(40000),
    38, // # of pairs
    3,  // # of bits per index
    code_na017Times,
    code_na052Codes
};

static const uint16_t code_na053Times[] = {
    51,
    232,
    51,
    512,
    51,
    792,
    51,
    2883,
};
static const uint8_t code_na053Codes[] = {
    0x22,
    0x21,
    0x40,
    0x1C,
    0x88,
    0x85,
    0x00,
    0x40,
};
static const struct IrCode code_na053Code = {
    freq_to_timerval(55556),
    30, // # of pairs
    2,  // # of bits per index
    code_na053Times,
    code_na053Codes
};

static const uint8_t code_na054Codes[] = {
    0x22,
    0x20,
    0x15,
    0x72,
    0x22,
    0x01,
    0x54,
};
static const struct IrCode code_na054Code = {
    freq_to_timerval(55556),
    28, // # of pairs
    2,  // # of bits per index
    code_na053Times,
    code_na054Codes
};

static const uint16_t code_na055Times[] = {
    3,
    10,
    3,
    20,
    3,
    30,
    3,
    12778,
};
static const uint8_t code_na055Codes[] = {
    0x81,
    0x51,
    0x14,
    0xB8,
    0x15,
    0x11,
    0x44,
};
static const struct IrCode code_na055Code = {
    0,  // Non-pulsed code
    27, // # of pairs
    2,  // # of bits per index
    code_na055Times,
    code_na055Codes
};

static const uint16_t code_na056Times[] = {
    55,
    193,
    57,
    192,
    57,
    384,
    58,
    0,
};
static const uint8_t code_na056Codes[] = {
    0x2A,
    0x57,
};
static const struct IrCode code_na056Code = {
    freq_to_timerval(37175),
    8, // # of pairs
    2, // # of bits per index
    code_na056Times,
    code_na056Codes
};

static const uint16_t code_na057Times[] = {
    45,
    148,
    46,
    148,
    46,
    351,
    46,
    2781,
};
static const uint8_t code_na057Codes[] = {
    0x2A,
    0x5D,
    0xA9,
    0x60,
};
static const struct IrCode code_na057Code = {
    freq_to_timerval(40000),
    14, // # of pairs
    2,  // # of bits per index
    code_na057Times,
    code_na057Codes
};

static const uint16_t code_na058Times[] = {
    22,
    101,
    22,
    219,
    23,
    101,
    23,
    219,
    31,
    218,
};
static const uint8_t code_na058Codes[] = {
    0x8D,
    0xA4,
    0x08,
    0x04,
    0x04,
    0x92,
    0x4C,
};
static const struct IrCode code_na058Code = {
    freq_to_timerval(33333),
    18, // # of pairs
    3,  // # of bits per index
    code_na058Times,
    code_na058Codes
};

static const uint8_t code_na059Codes[] = {
    0xA4,
    0x12,
    0x09,
    0x00,
    0x80,
    0x40,
    0x20,
    0x10,
    0x40,
    0x04,
    0x82,
    0x09,
    0x2A,
    0x38,
    0x40,
};
static const struct IrCode code_na059Code = {
    freq_to_timerval(40000),
    38, // # of pairs
    3,  // # of bits per index
    code_na017Times,
    code_na059Codes
};

static const uint8_t code_na060Codes[] = {
    0xA0,
    0x00,
    0x08,
    0x04,
    0x92,
    0x41,
    0x24,
    0x00,
    0x40,
    0x00,
    0x92,
    0x09,
    0x2A,
    0x38,
    0x00,
};
static const struct IrCode code_na060Code = {
    freq_to_timerval(40000),
    38, // # of pairs
    3,  // # of bits per index
    code_na017Times,
    code_na060Codes
};

static const uint8_t code_na061Codes[] = {
    0xA0,
    0x00,
    0x08,
    0x24,
    0x92,
    0x41,
    0x04,
    0x82,
    0x00,
    0x00,
    0x10,
    0x49,
    0x2A,
    0x38,
    0x00,
};
static const struct IrCode code_na061Code = {
    freq_to_timerval(40000),
    38, // # of pairs
    3,  // # of bits per index
    code_na017Times,
    code_na061Codes
};

static const uint8_t code_na062Codes[] = {
    0xA0,
    0x02,
    0x08,
    0x04,
    0x90,
    0x41,
    0x24,
    0x82,
    0x00,
    0x00,
    0x10,
    0x49,
    0x2A,
    0x38,
    0x00,
};
static const struct IrCode code_na062Code = {
    freq_to_timerval(40000),
    38, // # of pairs
    3,  // # of bits per index
    code_na017Times,
    code_na062Codes
};

static const uint8_t code_na063Codes[] = {
    0xA4,
    0x92,
    0x49,
    0x20,
    0x00,
    0x00,
    0x04,
    0x92,
    0x48,
    0x00,
    0x00,
    0x01,
    0x2A,
    0x38,
    0x40,
};
static const struct IrCode code_na063Code = {
    freq_to_timerval(40000),
    38, // # of pairs
    3,  // # of bits per index
    code_na017Times,
    code_na063Codes
};

static const uint8_t code_na064Codes[] = {
    0xC0,
    0x01,
    0x51,
    0x55,
    0x54,
    0x04,
    0x2C,
    0x00,
    0x15,
    0x15,
    0x55,
    0x40,
    0x40,
};
static const struct IrCode code_na064Code = {
    freq_to_timerval(57143),
    52, // # of pairs
    2,  // # of bits per index
    code_na001Times,
    code_na064Codes
};

static const uint16_t code_na065Times[] = {
    48,
    98,
    48,
    197,
    98,
    846,
    395,
    392,
    1953,
    392,
};
static const uint8_t code_na065Codes[] = {
    0x84, 0x92, 0x01, 0x24, 0x12, 0x00, 0x04, 0x80, 0x08, 0x09, 0x92, 0x48, 0x04, 0x90, 0x48,
    0x00, 0x12, 0x00, 0x20, 0x26, 0x49, 0x20, 0x12, 0x41, 0x20, 0x00, 0x48, 0x00, 0x80, 0x80,
};
static const struct IrCode code_na065Code = {
    freq_to_timerval(59172),
    78, // # of pairs
    3,  // # of bits per index
    code_na065Times,
    code_na065Codes
};

static const uint16_t code_na066Times[] = {
    38,
    276,
    165,
    154,
    415,
    155,
    742,
    154,
};
static const uint8_t code_na066Codes[] = {
    0xC0,
    0x45,
    0x02,
    0x01,
    0x14,
    0x08,
    0x04,
    0x50,
    0x00,
};
static const struct IrCode code_na066Code = {
    freq_to_timerval(38462),
    33, // # of pairs
    2,  // # of bits per index
    code_na066Times,
    code_na066Codes
};

static const uint8_t code_na067Codes[] = {
    0x80,
    0x02,
    0x49,
    0x24,
    0x90,
    0x00,
    0x00,
    0x80,
    0x00,
    0x04,
    0x12,
    0x49,
    0x2A,
    0xBA,
    0x00,
};
static const struct IrCode code_na067Code = {
    freq_to_timerval(40000),
    38, // # of pairs
    3,  // # of bits per index
    code_na044Times,
    code_na067Codes
};

static const uint16_t code_na068Times[] = {
    43,
    121,
    43,
    9437,
    130,
    45,
    131,
    45,
};
static const uint8_t code_na068Codes[] = {
    0x8C,
    0x30,
    0x0D,
    0xCC,
    0x30,
    0x0C,
};
static const struct IrCode code_na068Code = {
    freq_to_timerval(40000),
    24, // # of pairs
    2,  // # of bits per index
    code_na068Times,
    code_na068Codes
};

static const uint8_t code_na069Codes[] = {
    0xA0,
    0x00,
    0x00,
    0x04,
    0x92,
    0x49,
    0x24,
    0x82,
    0x00,
    0x00,
    0x10,
    0x49,
    0x2A,
    0x38,
    0x00,
};
static const struct IrCode code_na069Code = {
    freq_to_timerval(40000),
    38, // # of pairs
    3,  // # of bits per index
    code_na017Times,
    code_na069Codes
};

static const uint16_t code_na070Times[] = {
    27,
    76,
    27,
    182,
    27,
    183,
    27,
    3199,
};
static const uint8_t code_na070Codes[] = {
    0x40,
    0x02,
    0x08,
    0xA2,
    0xE0,
    0x00,
    0x82,
    0x28,
    0x40,
};
static const struct IrCode code_na070Code = {
    freq_to_timerval(38462),
    33, // # of pairs
    2,  // # of bits per index
    code_na070Times,
    code_na070Codes
};

static const uint16_t code_na071Times[] = {
    37,
    181,
    37,
    272,
};
static const uint8_t code_na071Codes[] = {
    0x11,
    0x40,
};
static const struct IrCode code_na071Code = {
    freq_to_timerval(55556),
    8, // # of pairs
    2, // # of bits per index
    code_na071Times,
    code_na071Codes
};

static const uint8_t code_na072Codes[] = {
    0xA0,
    0x90,
    0x00,
    0x00,
    0x90,
    0x00,
    0x00,
    0x10,
    0x40,
    0x04,
    0x82,
    0x09,
    0x2A,
    0x38,
    0x00,
};
static const struct IrCode code_na072Code = {
    freq_to_timerval(40000),
    38, // # of pairs
    3,  // # of bits per index
    code_na042Times,
    code_na072Codes
};

static const uint8_t code_na073Codes[] = {
    0xA0,
    0x82,
    0x08,
    0x24,
    0x10,
    0x41,
    0x00,
    0x00,
    0x00,
    0x24,
    0x92,
    0x49,
    0x0A,
    0x38,
    0x00,
};
static const struct IrCode code_na073Code = {
    freq_to_timerval(40000),
    38, // # of pairs
    3,  // # of bits per index
    code_na017Times,
    code_na073Codes
};

static const uint8_t code_na074Codes[] = {
    0xA4,
    0x00,
    0x41,
    0x00,
    0x92,
    0x08,
    0x20,
    0x02,
    0x00,
    0x04,
    0x90,
    0x49,
    0x2A,
    0x38,
    0x40,
};
static const struct IrCode code_na074Code = {
    freq_to_timerval(40000),
    38, // # of pairs
    3,  // # of bits per index
    code_na017Times,
    code_na074Codes
};

static const uint16_t code_na075Times[] = {
    51,
    98,
    51,
    194,
    102,
    931,
    390,
    390,
    390,
    391,
};
static const uint8_t code_na075Codes[] = {
    0x60, 0x00, 0x01, 0x04, 0x10, 0x49, 0x24, 0x82, 0x08, 0x2A,
    0x00, 0x00, 0x04, 0x10, 0x41, 0x24, 0x92, 0x08, 0x20, 0xA0,
};
static const struct IrCode code_na075Code = {
    freq_to_timerval(41667),
    52, // # of pairs
    3,  // # of bits per index
    code_na075Times,
    code_na075Codes
};

static const uint8_t code_na076Codes[] = {
    0xA0,
    0x92,
    0x09,
    0x04,
    0x00,
    0x40,
    0x20,
    0x10,
    0x40,
    0x04,
    0x82,
    0x09,
    0x2A,
    0x38,
    0x00,
};
static const struct IrCode code_na076Code = {
    freq_to_timerval(40000),
    38, // # of pairs
    3,  // # of bits per index
    code_na017Times,
    code_na076Codes
};

static const uint8_t code_na077Codes[] = {
    0x10,
    0xA2,
    0x62,
    0x31,
    0x98,
    0x51,
    0x31,
    0x18,
    0x00,
};
static const struct IrCode code_na077Code = {
    freq_to_timerval(35714),
    22, // # of pairs
    3,  // # of bits per index
    code_na031Times,
    code_na077Codes
};

static const uint16_t code_na078Times[] = {
    40,
    275,
    160,
    154,
    480,
    155,
};
static const uint8_t code_na078Codes[] = {
    0x80,
    0x45,
    0x04,
    0x01,
    0x14,
    0x10,
    0x04,
    0x50,
    0x40,
};
static const struct IrCode code_na078Code = {
    freq_to_timerval(38462),
    34, // # of pairs
    2,  // # of bits per index
    code_na078Times,
    code_na078Codes
};

static const uint8_t code_na079Codes[] = {
    0xA0,
    0x82,
    0x08,
    0x24,
    0x10,
    0x41,
    0x04,
    0x90,
    0x08,
    0x20,
    0x02,
    0x41,
    0x0A,
    0x38,
    0x00,
};
static const struct IrCode code_na079Code = {
    freq_to_timerval(40000),
    38, // # of pairs
    3,  // # of bits per index
    code_na017Times,
    code_na079Codes
};

static const uint8_t code_na080Codes[] = {
    0x81,
    0x50,
    0x40,
    0xB8,
    0x15,
    0x04,
    0x08,
};
static const struct IrCode code_na080Code = {
    0,  // Non-pulsed code
    27, // # of pairs
    2,  // # of bits per index
    code_na055Times,
    code_na080Codes
};

static const uint16_t code_na081Times[] = {
    48,
    52,
    48,
    409,
    48,
    504,
    48,
    9978,
};
static const uint8_t code_na081Codes[] = {
    0x18,
    0x46,
    0x18,
    0x68,
    0x47,
    0x18,
    0x46,
    0x18,
    0x68,
    0x44,
};
static const struct IrCode code_na081Code = {
    freq_to_timerval(40000),
    40, // # of pairs
    2,  // # of bits per index
    code_na081Times,
    code_na081Codes
};

static const uint16_t code_na082Times[] = {
    88,
    89,
    88,
    90,
    88,
    179,
    88,
    8888,
    177,
    90,
    177,
    179,
};
static const uint8_t code_na082Codes[] = {
    0x0A,
    0x12,
    0x49,
    0x2A,
    0xB2,
    0xA1,
    0x24,
    0x92,
    0xA8,
};
static const struct IrCode code_na082Code = {
    freq_to_timerval(35714),
    24, // # of pairs
    3,  // # of bits per index
    code_na082Times,
    code_na082Codes
};

static const uint8_t code_na083Codes[] = {
    0x10,
    0x92,
    0x49,
    0x46,
    0x33,
    0x09,
    0x24,
    0x94,
    0x60,
};
static const struct IrCode code_na083Code = {
    freq_to_timerval(35714),
    24, // # of pairs
    3,  // # of bits per index
    code_na031Times,
    code_na083Codes
};

static const uint16_t code_na084Times[] = {
    41,
    43,
    41,
    128,
    41,
    7476,
    336,
    171,
    338,
    169,
};
static const uint8_t code_na084Codes[] = {
    0x60, 0x80, 0x00, 0x00, 0x00, 0x08, 0x00, 0x00, 0x40, 0x20, 0x00, 0x00, 0x04,
    0x12, 0x48, 0x04, 0x12, 0x08, 0x2A, 0x02, 0x00, 0x00, 0x00, 0x00, 0x20, 0x00,
    0x01, 0x00, 0x80, 0x00, 0x00, 0x10, 0x49, 0x20, 0x10, 0x48, 0x20, 0x80,
};
static const struct IrCode code_na084Code = {
    freq_to_timerval(37037),
    100, // # of pairs
    3,   // # of bits per index
    code_na084Times,
    code_na084Codes
};

static const uint16_t code_na085Times[] = {
    55,
    60,
    55,
    165,
    55,
    2284,
    445,
    437,
    448,
    436,
};
static const uint8_t code_na085Codes[] = {
    0x64,
    0x00,
    0x00,
    0x00,
    0x00,
    0x40,
    0x00,
    0x80,
    0xA1,
    0x00,
    0x00,
    0x00,
    0x00,
    0x10,
    0x00,
    0x20,
    0x10,
};
static const struct IrCode code_na085Code = {
    freq_to_timerval(38462),
    44, // # of pairs
    3,  // # of bits per index
    code_na085Times,
    code_na085Codes
};

static const uint16_t code_na086Times[] = {
    42,
    46,
    42,
    126,
    42,
    6989,
    347,
    176,
    347,
    177,
};
static const uint8_t code_na086Codes[] = {
    0x60, 0x82, 0x08, 0x20, 0x82, 0x41, 0x04, 0x92, 0x00, 0x20, 0x80, 0x40, 0x00,
    0x90, 0x40, 0x04, 0x00, 0x41, 0x2A, 0x02, 0x08, 0x20, 0x82, 0x09, 0x04, 0x12,
    0x48, 0x00, 0x82, 0x01, 0x00, 0x02, 0x41, 0x00, 0x10, 0x01, 0x04, 0x80,
};
static const struct IrCode code_na086Code = {
    freq_to_timerval(37175),
    100, // # of pairs
    3,   // # of bits per index
    code_na086Times,
    code_na086Codes
};

static const uint16_t code_na087Times[] = {
    56,
    69,
    56,
    174,
    56,
    4165,
    56,
    9585,
    880,
    222,
    880,
    435,
};
static const uint8_t code_na087Codes[] = {
    0xA0,
    0x02,
    0x40,
    0x04,
    0x90,
    0x09,
    0x20,
    0x02,
    0x00,
    0x04,
    0x90,
    0x49,
    0x2A,
    0x38,
    0x00,
};
static const struct IrCode code_na087Code = {
    freq_to_timerval(38462),
    38, // # of pairs
    3,  // # of bits per index
    code_na087Times,
    code_na087Codes
};

static const uint8_t code_na088Codes[] = {
    0x80,
    0x00,
    0x40,
    0x04,
    0x12,
    0x08,
    0x04,
    0x92,
    0x40,
    0x00,
    0x00,
    0x09,
    0x2A,
    0xBA,
    0x00,
};
static const struct IrCode code_na088Code = {
    freq_to_timerval(38610),
    38, // # of pairs
    3,  // # of bits per index
    code_na009Times,
    code_na088Codes
};

static const uint8_t code_na089Codes[] = {
    0xA0,
    0x02,
    0x00,
    0x04,
    0x90,
    0x49,
    0x20,
    0x80,
    0x40,
    0x04,
    0x12,
    0x09,
    0x2B,
    0x3D,
    0x00,
};
static const struct IrCode code_na089Code = {
    freq_to_timerval(38462),
    38, // # of pairs
    3,  // # of bits per index
    code_na004Times,
    code_na089Codes
};

static const uint16_t code_na090Times[] = {
    88,
    90,
    88,
    91,
    88,
    181,
    88,
    8976,
    177,
    91,
    177,
    181,
};
static const uint8_t code_na090Codes[] = {
    0x10,
    0xAB,
    0x11,
    0x8C,
    0xC2,
    0xAC,
    0x46,
    0x00,
};
static const struct IrCode code_na090Code = {
    freq_to_timerval(35714),
    20, // # of pairs
    3,  // # of bits per index
    code_na090Times,
    code_na090Codes
};

static const uint16_t code_na091Times[] = {
    48,
    100,
    48,
    200,
    48,
    1050,
    400,
    400,
};
static const uint8_t code_na091Codes[] = {
    0xD5,
    0x41,
    0x51,
    0x40,
    0x14,
    0x04,
    0x2D,
    0x54,
    0x15,
    0x14,
    0x01,
    0x40,
    0x41,
};
static const struct IrCode code_na091Code = {
    freq_to_timerval(58824),
    52, // # of pairs
    2,  // # of bits per index
    code_na091Times,
    code_na091Codes
};

static const uint16_t code_na092Times[] = {
    54,
    56,
    54,
    170,
    54,
    4927,
    451,
    447,
};
static const uint8_t code_na092Codes[] = {
    0xD1,
    0x00,
    0x11,
    0x00,
    0x04,
    0x00,
    0x11,
    0x55,
    0x6D,
    0x10,
    0x01,
    0x10,
    0x00,
    0x40,
    0x01,
    0x15,
    0x55,
};
static const struct IrCode code_na092Code = {
    freq_to_timerval(38462),
    68, // # of pairs
    2,  // # of bits per index
    code_na092Times,
    code_na092Codes
};

static const uint16_t code_na093Times[] = {
    55,
    57,
    55,
    167,
    55,
    4400,
    895,
    448,
    897,
    447,
};
static const uint8_t code_na093Codes[] = {
    0x60, 0x90, 0x00, 0x20, 0x80, 0x00, 0x04, 0x02, 0x01, 0x00, 0x90, 0x48, 0x2A,
    0x02, 0x40, 0x00, 0x82, 0x00, 0x00, 0x10, 0x08, 0x04, 0x02, 0x41, 0x20, 0x80,
};
static const struct IrCode code_na093Code = {
    freq_to_timerval(38462),
    68, // # of pairs
    3,  // # of bits per index
    code_na093Times,
    code_na093Codes
};

static const uint8_t code_na094Codes[] = {
    0x10,
    0x94,
    0x62,
    0x31,
    0x98,
    0x4A,
    0x31,
    0x18,
    0x00,
};
static const struct IrCode code_na094Code = {
    freq_to_timerval(35714),
    22, // # of pairs
    3,  // # of bits per index
    code_na005Times,
    code_na094Codes
};

static const uint16_t code_na095Times[] = {
    56,
    58,
    56,
    174,
    56,
    4549,
    56,
    9448,
    440,
    446,
};
static const uint8_t code_na095Codes[] = {
    0x80,
    0x02,
    0x00,
    0x00,
    0x02,
    0x00,
    0x04,
    0x82,
    0x00,
    0x00,
    0x10,
    0x49,
    0x2A,
    0x17,
    0x08,
};
static const struct IrCode code_na095Code = {
    freq_to_timerval(38462),
    40, // # of pairs
    3,  // # of bits per index
    code_na095Times,
    code_na095Codes
};

static const uint8_t code_na096Codes[] = {
    0x80,
    0x80,
    0x40,
    0x04,
    0x92,
    0x49,
    0x20,
    0x92,
    0x00,
    0x04,
    0x00,
    0x49,
    0x2A,
    0xBA,
    0x00,
};
static const struct IrCode code_na096Code = {
    freq_to_timerval(38462),
    38, // # of pairs
    3,  // # of bits per index
    code_na009Times,
    code_na096Codes
};

static const uint8_t code_na097Codes[] = {
    0x84,
    0x80,
    0x00,
    0x24,
    0x10,
    0x41,
    0x00,
    0x80,
    0x01,
    0x24,
    0x12,
    0x48,
    0x0A,
    0xBA,
    0x40,
};
static const struct IrCode code_na097Code = {
    freq_to_timerval(38462),
    38, // # of pairs
    3,  // # of bits per index
    code_na009Times,
    code_na097Codes
};

static const uint8_t code_na098Codes[] = {
    0xA0,
    0x00,
    0x00,
    0x04,
    0x92,
    0x49,
    0x24,
    0x00,
    0x41,
    0x00,
    0x92,
    0x08,
    0x2B,
    0x3D,
    0x00,
};
static const struct IrCode code_na098Code = {
    freq_to_timerval(38462),
    38, // # of pairs
    3,  // # of bits per index
    code_na004Times,
    code_na098Codes
};

static const uint8_t code_na099Codes[] = {
    0x80,
    0x00,
    0x00,
    0x04,
    0x12,
    0x48,
    0x24,
    0x00,
    0x00,
    0x00,
    0x92,
    0x49,
    0x2A,
    0xBA,
    0x00,
};
static const struct IrCode code_na099Code = {
    freq_to_timerval(38462),
    38, // # of pairs
    3,  // # of bits per index
    code_na009Times,
    code_na099Codes
};

static const uint16_t code_na100Times[] = {
    43,
    171,
    45,
    60,
    45,
    170,
    54,
    2301,
};
static const uint8_t code_na100Codes[] = {
    0x29,
    0x59,
    0x65,
    0x55,
    0xEA,
    0x56,
    0x59,
    0x55,
    0x70,
};
static const struct IrCode code_na100Code = {
    freq_to_timerval(35842),
    34, // # of pairs
    2,  // # of bits per index
    code_na100Times,
    code_na100Codes
};

static const uint8_t code_na101Codes[] = {
    0xA0,
    0x00,
    0x09,
    0x04,
    0x92,
    0x40,
    0x20,
    0x00,
    0x00,
    0x04,
    0x92,
    0x49,
    0x2B,
    0x3D,
    0x00,
};
static const struct IrCode code_na101Code = {
    freq_to_timerval(38462),
    38, // # of pairs
    3,  // # of bits per index
    code_na004Times,
    code_na101Codes
};

static const uint16_t code_na102Times[] = {
    86,
    87,
    86,
    258,
    86,
    3338,
    346,
    348,
    348,
    347,
};
static const uint8_t code_na102Codes[] = {
    0x64, 0x02, 0x08, 0x00, 0x02, 0x09, 0x04, 0x12, 0x49, 0x0A,
    0x10, 0x08, 0x20, 0x00, 0x08, 0x24, 0x10, 0x49, 0x24, 0x10,
};
static const struct IrCode code_na102Code = {
    freq_to_timerval(40000),
    52, // # of pairs
    3,  // # of bits per index
    code_na102Times,
    code_na102Codes
};

static const uint8_t code_na103Codes[] = {
    0x80,
    0x02,
    0x00,
    0x00,
    0x02,
    0x00,
    0x04,
    0x92,
    0x00,
    0x00,
    0x00,
    0x49,
    0x2A,
    0x97,
    0x48,
};
static const struct IrCode code_na103Code = {
    freq_to_timerval(38462),
    40, // # of pairs
    3,  // # of bits per index
    code_na045Times,
    code_na103Codes
};

static const uint8_t code_na104Codes[] = {
    0xA4,
    0x00,
    0x49,
    0x00,
    0x92,
    0x00,
    0x20,
    0x02,
    0x00,
    0x04,
    0x90,
    0x49,
    0x2A,
    0x38,
    0x40,
};
static const struct IrCode code_na104Code = {
    freq_to_timerval(40000),
    38, // # of pairs
    3,  // # of bits per index
    code_na017Times,
    code_na104Codes
};

static const uint8_t code_na105Codes[] = {
    0xA4,
    0x80,
    0x00,
    0x20,
    0x12,
    0x49,
    0x04,
    0x92,
    0x49,
    0x20,
    0x00,
    0x00,
    0x0A,
    0x38,
    0x40,
};
static const struct IrCode code_na105Code = {
    freq_to_timerval(40000),
    38, // # of pairs
    3,  // # of bits per index
    code_na017Times,
    code_na105Codes
};

static const uint8_t code_na106Codes[] = {
    0x80,
    0x02,
    0x00,
    0x04,
    0x90,
    0x49,
    0x24,
    0x92,
    0x00,
    0x00,
    0x00,
    0x49,
    0x2A,
    0xBA,
    0x00,
};
static const struct IrCode code_na106Code = {
    freq_to_timerval(40000),
    38, // # of pairs
    3,  // # of bits per index
    code_na044Times,
    code_na106Codes
};

static const uint8_t code_na107Codes[] = {
    0x80,
    0x00,
    0x00,
    0x00,
    0x00,
    0x00,
    0x04,
    0x92,
    0x00,
    0x00,
    0x00,
    0x49,
    0x2A,
    0x97,
    0x48,
};
static const struct IrCode code_na107Code = {
    freq_to_timerval(38462),
    40, // # of pairs
    3,  // # of bits per index
    code_na045Times,
    code_na107Codes
};

static const uint8_t code_na108Codes[] = {
    0x80,
    0x90,
    0x40,
    0x00,
    0x90,
    0x40,
    0x04,
    0x92,
    0x00,
    0x00,
    0x00,
    0x49,
    0x2A,
    0x97,
    0x48,
};
static const struct IrCode code_na108Code = {
    freq_to_timerval(38462),
    40, // # of pairs
    3,  // # of bits per index
    code_na045Times,
    code_na108Codes
};

static const uint16_t code_na109Times[] = {
    58,
    61,
    58,
    211,
    58,
    9582,
    73,
    4164,
    883,
    211,
    1050,
    494,
};
static const uint8_t code_na109Codes[] = {
    0xA0,
    0x00,
    0x08,
    0x24,
    0x92,
    0x41,
    0x00,
    0x82,
    0x00,
    0x04,
    0x10,
    0x49,
    0x2E,
    0x28,
    0x00,
};
static const struct IrCode code_na109Code = {
    freq_to_timerval(40000),
    38, // # of pairs
    3,  // # of bits per index
    code_na109Times,
    code_na109Codes
};

static const uint8_t code_na110Codes[] = {
    0xA4,
    0x80,
    0x00,
    0x20,
    0x12,
    0x49,
    0x00,
    0x02,
    0x00,
    0x04,
    0x90,
    0x49,
    0x2A,
    0x38,
    0x40,
};
static const struct IrCode code_na110Code = {
    freq_to_timerval(40161),
    38, // # of pairs
    3,  // # of bits per index
    code_na017Times,
    code_na110Codes
};

static const uint8_t code_na111Codes[] = {
    0x84,
    0x92,
    0x49,
    0x20,
    0x00,
    0x00,
    0x04,
    0x92,
    0x00,
    0x00,
    0x00,
    0x49,
    0x2A,
    0xBA,
    0x40,
};
static const struct IrCode code_na111Code = {
    freq_to_timerval(40000),
    38, // # of pairs
    3,  // # of bits per index
    code_na044Times,
    code_na111Codes
};

static const uint8_t code_na112Codes[] = {
    0xA4,
    0x00,
    0x00,
    0x00,
    0x92,
    0x49,
    0x24,
    0x00,
    0x00,
    0x00,
    0x92,
    0x49,
    0x2B,
    0x3D,
    0x00,
};
static const struct IrCode code_na112Code = {
    freq_to_timerval(38462),
    38, // # of pairs
    3,  // # of bits per index
    code_na004Times,
    code_na112Codes
};

static const uint16_t code_na113Times[] = {
    56,
    54,
    56,
    166,
    56,
    3945,
    896,
    442,
    896,
    443,
};
static const uint8_t code_na113Codes[] = {
    0x60, 0x00, 0x00, 0x20, 0x02, 0x09, 0x04, 0x02, 0x01, 0x00, 0x90, 0x48, 0x2A,
    0x00, 0x00, 0x00, 0x80, 0x08, 0x24, 0x10, 0x08, 0x04, 0x02, 0x41, 0x20, 0x80,
};
static const struct IrCode code_na113Code = {
    freq_to_timerval(40000),
    68, // # of pairs
    3,  // # of bits per index
    code_na113Times,
    code_na113Codes
};

static const uint16_t code_na114Times[] = {
    44,
    50,
    44,
    147,
    44,
    447,
    44,
    2236,
    791,
    398,
    793,
    397,
};
static const uint8_t code_na114Codes[] = {
    0x84,
    0x10,
    0x40,
    0x08,
    0x82,
    0x08,
    0x01,
    0xD2,
    0x08,
    0x20,
    0x04,
    0x41,
    0x04,
    0x00,
    0x40,
};
static const struct IrCode code_na114Code = {
    freq_to_timerval(40000),
    38, // # of pairs
    3,  // # of bits per index
    code_na114Times,
    code_na114Codes
};

static const uint16_t code_na115Times[] = {
    81,
    86,
    81,
    296,
    81,
    3349,
    328,
    331,
    329,
    331,
};
static const uint8_t code_na115Codes[] = {
    0x60, 0x82, 0x00, 0x20, 0x80, 0x41, 0x04, 0x90, 0x41, 0x2A,
    0x02, 0x08, 0x00, 0x82, 0x01, 0x04, 0x12, 0x41, 0x04, 0x80,
};
static const struct IrCode code_na115Code = {
    freq_to_timerval(40000),
    52, // # of pairs
    3,  // # of bits per index
    code_na115Times,
    code_na115Codes
};

static const uint8_t code_na116Codes[] = {
    0xA0,
    0x00,
    0x40,
    0x04,
    0x92,
    0x09,
    0x24,
    0x00,
    0x40,
    0x00,
    0x92,
    0x09,
    0x2A,
    0x38,
    0x00,
};
static const struct IrCode code_na116Code = {
    freq_to_timerval(40000),
    38, // # of pairs
    3,  // # of bits per index
    code_na017Times,
    code_na116Codes
};

static const uint16_t code_na117Times[] = {
    49,
    54,
    49,
    158,
    49,
    420,
    49,
    2446,
    819,
    420,
    821,
    419,
};
static const uint8_t code_na117Codes[] = {
    0x84,
    0x00,
    0x00,
    0x08,
    0x12,
    0x40,
    0x01,
    0xD2,
    0x00,
    0x00,
    0x04,
    0x09,
    0x20,
    0x00,
    0x40,
};
static const struct IrCode code_na117Code = {
    freq_to_timerval(41667),
    38, // # of pairs
    3,  // # of bits per index
    code_na117Times,
    code_na117Codes
};

static const uint8_t code_na118Codes[] = {
    0x84,
    0x90,
    0x49,
    0x20,
    0x02,
    0x00,
    0x04,
    0x92,
    0x00,
    0x00,
    0x00,
    0x49,
    0x2A,
    0xBA,
    0x40,
};
static const struct IrCode code_na118Code = {
    freq_to_timerval(40000),
    38, // # of pairs
    3,  // # of bits per index
    code_na044Times,
    code_na118Codes
};

static const uint16_t code_na119Times[] = {
    55,
    63,
    55,
    171,
    55,
    4094,
    55,
    9508,
    881,
    219,
    881,
    438,
};
static const uint8_t code_na119Codes[] = {
    0xA0,
    0x10,
    0x00,
    0x04,
    0x82,
    0x49,
    0x20,
    0x02,
    0x00,
    0x04,
    0x90,
    0x49,
    0x2A,
    0x38,
    0x00,
};
static const struct IrCode code_na119Code = {
    freq_to_timerval(55556),
    38, // # of pairs
    3,  // # of bits per index
    code_na119Times,
    code_na119Codes
};

static const uint8_t code_na120Codes[] = {
    0xA0,
    0x12,
    0x00,
    0x04,
    0x80,
    0x49,
    0x24,
    0x92,
    0x40,
    0x00,
    0x00,
    0x09,
    0x2A,
    0x38,
    0x00,
};
static const struct IrCode code_na120Code = {
    freq_to_timerval(40000),
    38, // # of pairs
    3,  // # of bits per index
    code_na017Times,
    code_na120Codes
};

static const uint8_t code_na121Codes[] = {
    0xA0,
    0x00,
    0x40,
    0x04,
    0x92,
    0x09,
    0x20,
    0x02,
    0x00,
    0x04,
    0x90,
    0x49,
    0x2A,
    0x38,
    0x00,
};
static const struct IrCode code_na121Code = {
    freq_to_timerval(40000),
    38, // # of pairs
    3,  // # of bits per index
    code_na017Times,
    code_na121Codes
};

static const uint16_t code_na122Times[] = {
    80,
    95,
    80,
    249,
    80,
    3867,
    81,
    0,
    329,
    322,
};
static const uint8_t code_na122Codes[] = {
    0x80,
    0x00,
    0x00,
    0x00,
    0x12,
    0x49,
    0x24,
    0x90,
    0x0A,
    0x80,
    0x00,
    0x00,
    0x00,
    0x12,
    0x49,
    0x24,
    0x90,
    0x0B,
};
static const struct IrCode code_na122Code = {
    freq_to_timerval(52632),
    48, // # of pairs
    3,  // # of bits per index
    code_na122Times,
    code_na122Codes
};

static const uint8_t code_na123Codes[] = {
    0xA0,
    0x02,
    0x48,
    0x04,
    0x90,
    0x01,
    0x20,
    0x12,
    0x40,
    0x04,
    0x80,
    0x09,
    0x2A,
    0x38,
    0x00,
};
static const struct IrCode code_na123Code = {
    freq_to_timerval(40000),
    38, // # of pairs
    3,  // # of bits per index
    code_na017Times,
    code_na123Codes
};

static const uint16_t code_na124Times[] = {
    54,
    56,
    54,
    151,
    54,
    4092,
    54,
    8677,
    900,
    421,
    901,
    226,
};
static const uint8_t code_na124Codes[] = {
    0x80,
    0x00,
    0x48,
    0x04,
    0x92,
    0x01,
    0x20,
    0x00,
    0x00,
    0x04,
    0x92,
    0x49,
    0x2A,
    0xBA,
    0x00,
};
static const struct IrCode code_na124Code = {
    freq_to_timerval(40000),
    38, // # of pairs
    3,  // # of bits per index
    code_na124Times,
    code_na124Codes
};

static const uint8_t code_na125Codes[] = {
    0xA0,
    0x02,
    0x48,
    0x04,
    0x90,
    0x01,
    0x20,
    0x80,
    0x40,
    0x04,
    0x12,
    0x09,
    0x2A,
    0x38,
    0x00,
};
static const struct IrCode code_na125Code = {
    freq_to_timerval(55556),
    38, // # of pairs
    3,  // # of bits per index
    code_na119Times,
    code_na125Codes
};

static const uint8_t code_na126Codes[] = {
    0xA4,
    0x10,
    0x00,
    0x20,
    0x82,
    0x49,
    0x00,
    0x02,
    0x00,
    0x04,
    0x90,
    0x49,
    0x2A,
    0x38,
    0x40,
};
static const struct IrCode code_na126Code = {
    freq_to_timerval(40000),
    38, // # of pairs
    3,  // # of bits per index
    code_na017Times,
    code_na126Codes
};

static const uint16_t code_na127Times[] = {
    114,
    100,
    115,
    100,
    115,
    200,
    115,
    2706,
};
static const uint8_t code_na127Codes[] = {
    0x1B,
    0x59,
};
static const struct IrCode code_na127Code = {
    freq_to_timerval(25641),
    8, // # of pairs
    2, // # of bits per index
    code_na127Times,
    code_na127Codes
};

static const uint8_t code_na128Codes[] = {
    0x60, 0x02, 0x08, 0x00, 0x02, 0x49, 0x04, 0x12, 0x49, 0x0A,
    0x00, 0x08, 0x20, 0x00, 0x09, 0x24, 0x10, 0x49, 0x24, 0x00,
};
static const struct IrCode code_na128Code = {
    freq_to_timerval(40000),
    52, // # of pairs
    3,  // # of bits per index
    code_na102Times,
    code_na128Codes
};

static const uint8_t code_na129Codes[] = {
    0xA4,
    0x92,
    0x49,
    0x20,
    0x00,
    0x00,
    0x00,
    0x02,
    0x00,
    0x04,
    0x90,
    0x49,
    0x2A,
    0x38,
    0x40,
};
static const struct IrCode code_na129Code = {
    freq_to_timerval(40000),
    38, // # of pairs
    3,  // # of bits per index
    code_na017Times,
    code_na129Codes
};

static const uint16_t code_na130Times[] = {
    88,
    90,
    88,
    258,
    88,
    2247,
    358,
    349,
    358,
    350,
};
static const uint8_t code_na130Codes[] = {
    0x64, 0x00, 0x08, 0x24, 0x82, 0x09, 0x24, 0x10, 0x01, 0x0A,
    0x10, 0x00, 0x20, 0x92, 0x08, 0x24, 0x90, 0x40, 0x04, 0x10,
};
static const struct IrCode code_na130Code = {
    freq_to_timerval(37037),
    52, // # of pairs
    3,  // # of bits per index
    code_na130Times,
    code_na130Codes
};

static const uint8_t code_na131Codes[] = {
    0xA0,
    0x10,
    0x40,
    0x04,
    0x82,
    0x09,
    0x24,
    0x82,
    0x40,
    0x00,
    0x10,
    0x09,
    0x2A,
    0x38,
    0x00,
};
static const struct IrCode code_na131Code = {
    freq_to_timerval(40000),
    38, // # of pairs
    3,  // # of bits per index
    code_na042Times,
    code_na131Codes
};

static const uint16_t code_na132Times[] = {
    28,
    106,
    28,
    238,
    28,
    370,
    28,
    1173,
};
static const uint8_t code_na132Codes[] = {
    0x22,
    0x20,
    0x00,
    0x17,
    0x22,
    0x20,
    0x00,
    0x14,
};
static const struct IrCode code_na132Code = {
    freq_to_timerval(83333),
    32, // # of pairs
    2,  // # of bits per index
    code_na132Times,
    code_na132Codes
};

static const uint16_t code_na133Times[] = {
    13,
    741,
    15,
    489,
    15,
    740,
    17,
    4641,
    18,
    0,
};
static const uint8_t code_na133Codes[] = {
    0x09,
    0x24,
    0x49,
    0x48,
    0xB4,
    0x92,
    0x44,
    0x94,
    0x8C,
};
static const struct IrCode code_na133Code = {
    freq_to_timerval(41667),
    24, // # of pairs
    3,  // # of bits per index
    code_na133Times,
    code_na133Codes
};

static const uint8_t code_na134Codes[] = {
    0x60, 0x90, 0x00, 0x24, 0x10, 0x00, 0x04, 0x92, 0x00, 0x00, 0x00, 0x49, 0x2A,
    0x02, 0x40, 0x00, 0x90, 0x40, 0x00, 0x12, 0x48, 0x00, 0x00, 0x01, 0x24, 0x80,
};
static const struct IrCode code_na134Code = {
    freq_to_timerval(40000),
    68, // # of pairs
    3,  // # of bits per index
    code_na113Times,
    code_na134Codes
};

static const uint16_t code_na135Times[] = {
    53,
    59,
    53,
    171,
    53,
    2301,
    892,
    450,
    895,
    448,
};
static const uint8_t code_na135Codes[] = {
    0x60, 0x12, 0x49, 0x00, 0x00, 0x09, 0x00, 0x00, 0x49, 0x24, 0x80, 0x00, 0x00, 0x12, 0x49, 0x24, 0xA8,
    0x01, 0x24, 0x90, 0x00, 0x00, 0x90, 0x00, 0x04, 0x92, 0x48, 0x00, 0x00, 0x01, 0x24, 0x92, 0x48,
};
static const struct IrCode code_na135Code = {
    freq_to_timerval(38462),
    88, // # of pairs
    3,  // # of bits per index
    code_na135Times,
    code_na135Codes
};

static const uint16_t code_na136Times[] = {
    53,
    59,
    53,
    171,
    53,
    2301,
    55,
    0,
    892,
    450,
    895,
    448,
};
static const uint8_t code_na136Codes[] = {
    0x84, 0x82, 0x49, 0x00, 0x00, 0x00, 0x20, 0x00, 0x49, 0x24, 0x80, 0x00, 0x00, 0x12, 0x49, 0x24, 0xAA,
    0x48, 0x24, 0x90, 0x00, 0x00, 0x02, 0x00, 0x04, 0x92, 0x48, 0x00, 0x00, 0x01, 0x24, 0x92, 0x4B,
};
static const struct IrCode code_na136Code = {
    freq_to_timerval(38610),
    88, // # of pairs
    3,  // # of bits per index
    code_na136Times,
    code_na136Codes
};

static const uint16_t code_eu000Times[] = {
    43,
    47,
    43,
    91,
    43,
    8324,
    88,
    47,
    133,
    133,
    264,
    90,
    264,
    91,
};
static const uint8_t code_eu000Codes[] = {
    0xA4,
    0x08,
    0x00,
    0x00,
    0x00,
    0x00,
    0x64,
    0x2C,
    0x40,
    0x80,
    0x00,
    0x00,
    0x00,
    0x06,
    0x41,
};
static const struct IrCode code_eu000Code = {
    freq_to_timerval(35714),
    40, // # of pairs
    3,  // # of bits per index
    code_eu000Times,
    code_eu000Codes
};

static const uint16_t code_eu001Times[] = {
    47,
    265,
    51,
    54,
    51,
    108,
    51,
    263,
    51,
    2053,
    51,
    11647,
    100,
    109,
};
static const uint8_t code_eu001Codes[] = {
    0x04,
    0x92,
    0x49,
    0x26,
    0x35,
    0x89,
    0x24,
    0x9A,
    0xD6,
    0x24,
    0x92,
    0x48,
};
static const struct IrCode code_eu001Code = {
    freq_to_timerval(30303),
    31, // # of pairs
    3,  // # of bits per index
    code_eu001Times,
    code_eu001Codes
};

static const uint16_t code_eu002Times[] = {
    43,
    206,
    46,
    204,
    46,
    456,
    46,
    3488,
};
static const uint8_t code_eu002Codes[] = {
    0x1A,
    0x56,
    0xA6,
    0xD6,
    0x95,
    0xA9,
    0x90,
};
static const struct IrCode code_eu002Code = {
    freq_to_timerval(33333),
    26, // # of pairs
    2,  // # of bits per index
    code_eu002Times,
    code_eu002Codes
};

static const uint16_t code_eu004Times[] = {
    44,
    45,
    44,
    131,
    44,
    7462,
    346,
    176,
    346,
    178,
};
static const uint8_t code_eu004Codes[] = {
    0x60, 0x80, 0x00, 0x00, 0x00, 0x08, 0x00, 0x00, 0x00, 0x20, 0x00, 0x00, 0x04,
    0x12, 0x48, 0x04, 0x12, 0x48, 0x2A, 0x02, 0x00, 0x00, 0x00, 0x00, 0x20, 0x00,
    0x00, 0x00, 0x80, 0x00, 0x00, 0x10, 0x49, 0x20, 0x10, 0x49, 0x20, 0x80,
};
static const struct IrCode code_eu004Code = {
    freq_to_timerval(37037),
    100, // # of pairs
    3,   // # of bits per index
    code_eu004Times,
    code_eu004Codes
};

static const uint16_t code_eu005Times[] = {
    24,
    190,
    25,
    80,
    25,
    190,
    25,
    4199,
    25,
    4799,
};
static const uint8_t code_eu005Codes[] = {
    0x04, 0x92, 0x52, 0x28, 0x92, 0x8C, 0x44, 0x92, 0x89, 0x45, 0x24, 0x53,
    0x44, 0x92, 0x52, 0x28, 0x92, 0x8C, 0x44, 0x92, 0x89, 0x45, 0x24, 0x51,
};
static const struct IrCode code_eu005Code = {
    freq_to_timerval(38610),
    64, // # of pairs
    3,  // # of bits per index
    code_eu005Times,
    code_eu005Codes
};

static const uint16_t code_eu006Times[] = {
    53,
    63,
    53,
    172,
    53,
    4472,
    54,
    0,
    455,
    468,
};
static const uint8_t code_eu006Codes[] = {
    0x84, 0x90, 0x00, 0x04, 0x90, 0x00, 0x00, 0x80, 0x00, 0x04, 0x12, 0x49, 0x2A,
    0x12, 0x40, 0x00, 0x12, 0x40, 0x00, 0x02, 0x00, 0x00, 0x10, 0x49, 0x24, 0xB0,
};
static const struct IrCode code_eu006Code = {
    freq_to_timerval(38462),
    68, // # of pairs
    3,  // # of bits per index
    code_eu006Times,
    code_eu006Codes
};

static const uint16_t code_eu007Times[] = {
    50,
    54,
    50,
    159,
    50,
    2307,
    838,
    422,
};
static const uint8_t code_eu007Codes[] = {
    0xD4,
    0x00,
    0x15,
    0x10,
    0x25,
    0x00,
    0x05,
    0x44,
    0x09,
    0x40,
    0x01,
    0x51,
    0x01,
};
static const struct IrCode code_eu007Code = {
    freq_to_timerval(38462),
    52, // # of pairs
    2,  // # of bits per index
    code_eu007Times,
    code_eu007Codes
};

static const uint8_t code_eu008Codes[] = {
    0xA0,
    0x00,
    0x41,
    0x04,
    0x92,
    0x08,
    0x24,
    0x90,
    0x40,
    0x00,
    0x02,
    0x09,
    0x2B,
    0x3D,
    0x00,
};
static const struct IrCode code_eu008Code = {
    freq_to_timerval(38462),
    38, // # of pairs
    3,  // # of bits per index
    code_na004Times,
    code_eu008Codes
};

static const uint8_t code_eu011Codes[] = {
    0x84,
    0x00,
    0x48,
    0x04,
    0x02,
    0x01,
    0x04,
    0x80,
    0x09,
    0x00,
    0x12,
    0x40,
    0x2A,
    0xBA,
    0x40,
};
static const struct IrCode code_eu011Code = {
    freq_to_timerval(38462),
    38, // # of pairs
    3,  // # of bits per index
    code_na009Times,
    code_eu011Codes
};

static const uint16_t code_eu012Times[] = {
    46,
    206,
    46,
    459,
    46,
    3447,
};
static const uint8_t code_eu012Codes[] = {
    0x05,
    0x01,
    0x51,
    0x81,
    0x40,
    0x54,
    0x40,
};
static const struct IrCode code_eu012Code = {
    freq_to_timerval(33445),
    26, // # of pairs
    2,  // # of bits per index
    code_eu012Times,
    code_eu012Codes
};

static const uint16_t code_eu013Times[] = {
    53,
    59,
    53,
    171,
    53,
    2302,
    895,
    449,
};
static const uint8_t code_eu013Codes[] = {
    0xD4, 0x55, 0x00, 0x00, 0x40, 0x15, 0x54, 0x00, 0x01, 0x55, 0x56,
    0xD4, 0x55, 0x00, 0x00, 0x40, 0x15, 0x54, 0x00, 0x01, 0x55, 0x55,
};
static const struct IrCode code_eu013Code = {
    freq_to_timerval(38462),
    88, // # of pairs
    2,  // # of bits per index
    code_eu013Times,
    code_eu013Codes
};

static const uint16_t code_eu015Times[] = {
    53,
    54,
    53,
    156,
    53,
    2542,
    851,
    425,
    853,
    424,
};
static const uint8_t code_eu015Codes[] = {
    0x60, 0x82, 0x08, 0x24, 0x10, 0x41, 0x00, 0x12, 0x40, 0x04, 0x80, 0x09, 0x2A, 0x02, 0x08, 0x20, 0x90,
    0x41, 0x04, 0x00, 0x49, 0x00, 0x12, 0x00, 0x24, 0xA8, 0x08, 0x20, 0x82, 0x41, 0x04, 0x10, 0x01, 0x24,
    0x00, 0x48, 0x00, 0x92, 0xA0, 0x20, 0x82, 0x09, 0x04, 0x10, 0x40, 0x04, 0x90, 0x01, 0x20, 0x02, 0x48,
};
static const struct IrCode code_eu015Code = {
    freq_to_timerval(38462),
    136, // # of pairs
    3,   // # of bits per index
    code_eu015Times,
    code_eu015Codes
};

static const uint16_t code_eu016Times[] = {
    28,
    92,
    28,
    213,
    28,
    214,
    28,
    2771,
};
static const uint8_t code_eu016Codes[] = {
    0x68,
    0x08,
    0x20,
    0x00,
    0xEA,
    0x02,
    0x08,
    0x00,
    0x10,
};
static const struct IrCode code_eu016Code = {
    freq_to_timerval(33333),
    34, // # of pairs
    2,  // # of bits per index
    code_eu016Times,
    code_eu016Codes
};

static const uint16_t code_eu017Times[] = {
    15,
    844,
    16,
    557,
    16,
    844,
    16,
    5224,
};
static const uint8_t code_eu017Codes[] = {
    0x1A,
    0x9A,
    0x9B,
    0x9A,
    0x9A,
    0x99,
};
static const struct IrCode code_eu017Code = {
    freq_to_timerval(33333),
    24, // # of pairs
    2,  // # of bits per index
    code_eu017Times,
    code_eu017Codes
};

static const uint8_t code_eu018Codes[] = {
    0xA0,
    0x02,
    0x48,
    0x04,
    0x90,
    0x01,
    0x20,
    0x12,
    0x40,
    0x04,
    0x80,
    0x09,
    0x2B,
    0x3D,
    0x00,
};
static const struct IrCode code_eu018Code = {
    freq_to_timerval(38462),
    38, // # of pairs
    3,  // # of bits per index
    code_na004Times,
    code_eu018Codes
};

static const uint16_t code_eu019Times[] = {
    50,
    54,
    50,
    158,
    50,
    418,
    50,
    2443,
    843,
    418,
};
static const uint8_t code_eu019Codes[] = {
    0x80,
    0x80,
    0x00,
    0x08,
    0x12,
    0x40,
    0x01,
    0xC0,
    0x40,
    0x00,
    0x04,
    0x09,
    0x20,
    0x00,
    0x00,
};
static const struct IrCode code_eu019Code = {
    freq_to_timerval(38462),
    38, // # of pairs
    3,  // # of bits per index
    code_eu019Times,
    code_eu019Codes
};

static const uint16_t code_eu020Times[] = {
    48,
    301,
    48,
    651,
    48,
    1001,
    48,
    3001,
};
static const uint8_t code_eu020Codes[] = {
    0x22,
    0x20,
    0x00,
    0x01,
    0xC8,
    0x88,
    0x00,
    0x00,
    0x40,
};
static const struct IrCode code_eu020Code = {
    freq_to_timerval(35714),
    34, // # of pairs
    2,  // # of bits per index
    code_eu020Times,
    code_eu020Codes
};

static const uint8_t code_eu021Codes[] = {
    0x84,
    0x80,
    0x00,
    0x20,
    0x82,
    0x49,
    0x00,
    0x02,
    0x00,
    0x04,
    0x90,
    0x49,
    0x2A,
    0xBA,
    0x40,
};
static const struct IrCode code_eu021Code = {
    freq_to_timerval(38462),
    38, // # of pairs
    3,  // # of bits per index
    code_na009Times,
    code_eu021Codes
};

static const uint8_t code_eu022Codes[] = {
    0xA4,
    0x80,
    0x41,
    0x00,
    0x12,
    0x08,
    0x24,
    0x90,
    0x40,
    0x00,
    0x02,
    0x09,
    0x2B,
    0x3D,
    0x00,
};
static const struct IrCode code_eu022Code = {
    freq_to_timerval(38462),
    38, // # of pairs
    3,  // # of bits per index
    code_na004Times,
    code_eu022Codes
};

static const uint8_t code_eu024Codes[] = {
    0xA0,
    0x02,
    0x48,
    0x04,
    0x90,
    0x01,
    0x20,
    0x00,
    0x40,
    0x04,
    0x92,
    0x09,
    0x2B,
    0x3D,
    0x00,
};
static const struct IrCode code_eu024Code = {
    freq_to_timerval(38462),
    38, // # of pairs
    3,  // # of bits per index
    code_na004Times,
    code_eu024Codes
};

static const uint16_t code_eu025Times[] = {
    49,
    52,
    49,
    102,
    49,
    250,
    49,
    252,
    49,
    2377,
    49,
    12009,
    100,
    52,
    100,
    102,
};
static const uint8_t code_eu025Codes[] = {
    0x47,
    0x00,
    0x23,
    0x3C,
    0x01,
    0x59,
    0xE0,
    0x04,
};
static const struct IrCode code_eu025Code = {
    freq_to_timerval(31250),
    21, // # of pairs
    3,  // # of bits per index
    code_eu025Times,
    code_eu025Codes
};

static const uint16_t code_eu026Times[] = {
    14,
    491,
    14,
    743,
    14,
    4926,
};
static const uint8_t code_eu026Codes[] = {
    0x55,
    0x40,
    0x42,
    0x55,
    0x40,
    0x41,
};
static const struct IrCode code_eu026Code = {
    freq_to_timerval(38462),
    24, // # of pairs
    2,  // # of bits per index
    code_eu026Times,
    code_eu026Codes
};

static const uint8_t code_eu027Codes[] = {
    0xA0,
    0x82,
    0x08,
    0x24,
    0x10,
    0x41,
    0x04,
    0x10,
    0x01,
    0x20,
    0x82,
    0x48,
    0x0B,
    0x3D,
    0x00,
};
static const struct IrCode code_eu027Code = {
    freq_to_timerval(38462),
    38, // # of pairs
    3,  // # of bits per index
    code_na004Times,
    code_eu027Codes
};

static const uint16_t code_eu028Times[] = {
    47,
    267,
    50,
    55,
    50,
    110,
    50,
    265,
    50,
    2055,
    50,
    12117,
    100,
    57,
};
static const uint8_t code_eu028Codes[] = {
    0x04,
    0x92,
    0x49,
    0x26,
    0x34,
    0x72,
    0x24,
    0x9A,
    0xD1,
    0xC8,
    0x92,
    0x48,
};
static const struct IrCode code_eu028Code = {
    freq_to_timerval(30303),
    31, // # of pairs
    3,  // # of bits per index
    code_eu028Times,
    code_eu028Codes
};

static const uint16_t code_eu029Times[] = {
    50,
    50,
    50,
    99,
    50,
    251,
    50,
    252,
    50,
    1445,
    50,
    11014,
    102,
    49,
    102,
    98,
};
static const uint8_t code_eu029Codes[] = {
    0x47,
    0x00,
    0x00,
    0x00,
    0x00,
    0x04,
    0x64,
    0x62,
    0x00,
    0xE0,
    0x00,
    0x2B,
    0x23,
    0x10,
    0x07,
    0x00,
    0x00,
    0x80,
};
static const struct IrCode code_eu029Code = {
    freq_to_timerval(34483),
    46, // # of pairs
    3,  // # of bits per index
    code_eu029Times,
    code_eu029Codes
};

static const uint8_t code_eu030Codes[] = {
    0xA0,
    0x10,
    0x00,
    0x04,
    0x82,
    0x49,
    0x20,
    0x02,
    0x00,
    0x04,
    0x90,
    0x49,
    0x2B,
    0x3D,
    0x00,
};
static const struct IrCode code_eu030Code = {
    freq_to_timerval(38462),
    38, // # of pairs
    3,  // # of bits per index
    code_na004Times,
    code_eu030Codes
};

static const uint16_t code_eu031Times[] = {
    53,
    53,
    53,
    160,
    53,
    1697,
    838,
    422,
};
static const uint8_t code_eu031Codes[] = {
    0xD5,
    0x50,
    0x15,
    0x11,
    0x65,
    0x54,
    0x05,
    0x44,
    0x59,
    0x55,
    0x01,
    0x51,
    0x15,
};
static const struct IrCode code_eu031Code = {
    freq_to_timerval(38462),
    52, // # of pairs
    2,  // # of bits per index
    code_eu031Times,
    code_eu031Codes
};

static const uint16_t code_eu032Times[] = {
    49,
    205,
    49,
    206,
    49,
    456,
    49,
    3690,
};
static const uint8_t code_eu032Codes[] = {
    0x1A,
    0x56,
    0xA5,
    0xD6,
    0x95,
    0xA9,
    0x40,
};
static const struct IrCode code_eu032Code = {
    freq_to_timerval(33333),
    26, // # of pairs
    2,  // # of bits per index
    code_eu032Times,
    code_eu032Codes
};

static const uint16_t code_eu033Times[] = {
    48,
    150,
    50,
    149,
    50,
    347,
    50,
    2936,
};
static const uint8_t code_eu033Codes[] = {
    0x2A,
    0x5D,
    0xA9,
    0x60,
};
static const struct IrCode code_eu033Code = {
    freq_to_timerval(38462),
    14, // # of pairs
    2,  // # of bits per index
    code_eu033Times,
    code_eu033Codes
};

static const uint8_t code_eu034Codes[] = {
    0xA0,
    0x02,
    0x40,
    0x04,
    0x90,
    0x09,
    0x20,
    0x02,
    0x00,
    0x04,
    0x90,
    0x49,
    0x2B,
    0x3D,
    0x00,
};
static const struct IrCode code_eu034Code = {
    freq_to_timerval(38462),
    38, // # of pairs
    3,  // # of bits per index
    code_na004Times,
    code_eu034Codes
};

static const uint8_t code_eu036Codes[] = {
    0xA4,
    0x00,
    0x49,
    0x00,
    0x92,
    0x00,
    0x20,
    0x02,
    0x00,
    0x04,
    0x90,
    0x49,
    0x2B,
    0x3D,
    0x00,
};
static const struct IrCode code_eu036Code = {
    freq_to_timerval(38462),
    38, // # of pairs
    3,  // # of bits per index
    code_na004Times,
    code_eu036Codes
};

static const uint16_t code_eu037Times[] = {
    14,
    491,
    14,
    743,
    14,
    5178,
};
static const uint8_t code_eu037Codes[] = {
    0x45,
    0x50,
    0x02,
    0x45,
    0x50,
    0x01,
};
static const struct IrCode code_eu037Code = {
    freq_to_timerval(38462),
    24, // # of pairs
    2,  // # of bits per index
    code_eu037Times,
    code_eu037Codes
};

static const uint16_t code_eu038Times[] = {
    3,
    1002,
    3,
    1495,
    3,
    3059,
};
static const uint8_t code_eu038Codes[] = {
    0x05,
    0x60,
    0x54,
};
static const struct IrCode code_eu038Code = {
    0,  // Non-pulsed code
    11, // # of pairs
    2,  // # of bits per index
    code_eu038Times,
    code_eu038Codes
};

static const uint16_t code_eu039Times[] = {
    13,
    445,
    13,
    674,
    13,
    675,
    13,
    4583,
};
static const uint8_t code_eu039Codes[] = {
    0x6A,
    0x82,
    0x83,
    0xAA,
    0x82,
    0x81,
};
static const struct IrCode code_eu039Code = {
    freq_to_timerval(40161),
    24, // # of pairs
    2,  // # of bits per index
    code_eu039Times,
    code_eu039Codes
};

static const uint16_t code_eu040Times[] = {
    85,
    89,
    85,
    264,
    85,
    3402,
    347,
    350,
    348,
    350,
};
static const uint8_t code_eu040Codes[] = {
    0x60, 0x90, 0x40, 0x20, 0x80, 0x40, 0x20, 0x90, 0x41, 0x2A,
    0x02, 0x41, 0x00, 0x82, 0x01, 0x00, 0x82, 0x41, 0x04, 0x80,
};
static const struct IrCode code_eu040Code = {
    freq_to_timerval(35714),
    52, // # of pairs
    3,  // # of bits per index
    code_eu040Times,
    code_eu040Codes
};

static const uint16_t code_eu041Times[] = {
    46,
    300,
    49,
    298,
    49,
    648,
    49,
    997,
    49,
    3056,
};
static const uint8_t code_eu041Codes[] = {
    0x0C,
    0xB2,
    0xCA,
    0x49,
    0x13,
    0x0B,
    0x2C,
    0xB2,
    0x92,
    0x44,
    0xB0,
};
static const struct IrCode code_eu041Code = {
    freq_to_timerval(33333),
    28, // # of pairs
    3,  // # of bits per index
    code_eu041Times,
    code_eu041Codes
};

static const uint8_t code_eu042Codes[] = {
    0x80,
    0x00,
    0x00,
    0x24,
    0x92,
    0x09,
    0x00,
    0x82,
    0x00,
    0x04,
    0x10,
    0x49,
    0x2A,
    0xBA,
    0x00,
};
static const struct IrCode code_eu042Code = {
    freq_to_timerval(38462),
    38, // # of pairs
    3,  // # of bits per index
    code_na009Times,
    code_eu042Codes
};

static const uint16_t code_eu043Times[] = {
    1037,
    4216,
    1040,
    0,
};
static const uint8_t code_eu043Codes[] = {
    0x10,
};
static const struct IrCode code_eu043Code = {
    freq_to_timerval(41667),
    2, // # of pairs
    2, // # of bits per index
    code_eu043Times,
    code_eu043Codes
};

static const uint8_t code_eu044Codes[] = {
    0xA0,
    0x02,
    0x01,
    0x04,
    0x90,
    0x48,
    0x20,
    0x00,
    0x00,
    0x04,
    0x92,
    0x49,
    0x2B,
    0x3D,
    0x00,
};
static const struct IrCode code_eu044Code = {
    freq_to_timerval(38462),
    38, // # of pairs
    3,  // # of bits per index
    code_na004Times,
    code_eu044Codes
};

static const uint16_t code_eu045Times[] = {
    152,
    471,
    154,
    156,
    154,
    469,
    154,
    2947,
};
static const uint8_t code_eu045Codes[] = {
    0x16,
    0xE5,
    0x90,
};
static const struct IrCode code_eu045Code = {
    freq_to_timerval(41667),
    10, // # of pairs
    2,  // # of bits per index
    code_eu045Times,
    code_eu045Codes
};

static const uint16_t code_eu046Times[] = {
    15,
    493,
    16,
    493,
    16,
    698,
    16,
    1414,
};
static const uint8_t code_eu046Codes[] = {
    0x16,
    0xAB,
    0x56,
    0xA9,
};
static const struct IrCode code_eu046Code = {
    freq_to_timerval(34602),
    16, // # of pairs
    2,  // # of bits per index
    code_eu046Times,
    code_eu046Codes
};

static const uint16_t code_eu047Times[] = {
    3,
    496,
    3,
    745,
    3,
    1488,
};
static const uint8_t code_eu047Codes[] = {
    0x41,
    0x24,
    0x12,
    0x41,
    0x00,
};
static const struct IrCode code_eu047Code = {
    0,  // Non-pulsed code
    17, // # of pairs
    2,  // # of bits per index
    code_eu047Times,
    code_eu047Codes
};

static const uint8_t code_eu048Codes[] = {
    0x80,
    0x00,
    0x00,
    0x24,
    0x82,
    0x49,
    0x04,
    0x80,
    0x40,
    0x00,
    0x12,
    0x09,
    0x2A,
    0xBA,
    0x00,
};
static const struct IrCode code_eu048Code = {
    freq_to_timerval(38462),
    38, // # of pairs
    3,  // # of bits per index
    code_na009Times,
    code_eu048Codes
};

static const uint16_t code_eu049Times[] = {
    55,
    55,
    55,
    167,
    55,
    4577,
    55,
    9506,
    448,
    445,
    450,
    444,
};
static const uint8_t code_eu049Codes[] = {
    0x80,
    0x92,
    0x00,
    0x00,
    0x92,
    0x00,
    0x00,
    0x10,
    0x40,
    0x04,
    0x82,
    0x09,
    0x2A,
    0x97,
    0x48,
};
static const struct IrCode code_eu049Code = {
    freq_to_timerval(38462),
    40, // # of pairs
    3,  // # of bits per index
    code_eu049Times,
    code_eu049Codes
};

static const uint16_t code_eu050Times[] = {
    91,
    88,
    91,
    267,
    91,
    3621,
    361,
    358,
    361,
    359,
};
static const uint8_t code_eu050Codes[] = {
    0x60,
    0x00,
    0x00,
    0x00,
    0x12,
    0x49,
    0x24,
    0x92,
    0x42,
    0x80,
    0x00,
    0x00,
    0x00,
    0x12,
    0x49,
    0x24,
    0x92,
    0x40,
};
static const struct IrCode code_eu050Code = {
    freq_to_timerval(33333),
    48, // # of pairs
    3,  // # of bits per index
    code_eu050Times,
    code_eu050Codes
};

static const uint16_t code_eu051Times[] = {
    84,
    88,
    84,
    261,
    84,
    3360,
    347,
    347,
    347,
    348,
};
static const uint8_t code_eu051Codes[] = {
    0x60, 0x82, 0x00, 0x20, 0x80, 0x41, 0x04, 0x90, 0x41, 0x2A,
    0x02, 0x08, 0x00, 0x82, 0x01, 0x04, 0x12, 0x41, 0x04, 0x80,
};
static const struct IrCode code_eu051Code = {
    freq_to_timerval(38462),
    52, // # of pairs
    3,  // # of bits per index
    code_eu051Times,
    code_eu051Codes
};

static const uint16_t code_eu052Times[] = {
    16,
    838,
    17,
    558,
    17,
    839,
    17,
    6328,
};
static const uint8_t code_eu052Codes[] = {
    0x1A,
    0x9A,
    0x9B,
    0x9A,
    0x9A,
    0x99,
};
static const struct IrCode code_eu052Code = {
    freq_to_timerval(31250),
    24, // # of pairs
    2,  // # of bits per index
    code_eu052Times,
    code_eu052Codes
};

static const uint8_t code_eu053Codes[] = {
    0x26,
    0xAB,
    0x66,
    0xAA,
};
static const struct IrCode code_eu053Code = {
    freq_to_timerval(34483),
    16, // # of pairs
    2,  // # of bits per index
    code_eu046Times,
    code_eu053Codes
};

static const uint16_t code_eu054Times[] = {
    49,
    53,
    49,
    104,
    49,
    262,
    49,
    264,
    49,
    8030,
    100,
    103,
};
static const uint8_t code_eu054Codes[] = {
    0x40,
    0x1A,
    0x23,
    0x00,
    0xD0,
    0x80,
};
static const struct IrCode code_eu054Code = {
    freq_to_timerval(31250),
    14, // # of pairs
    3,  // # of bits per index
    code_eu054Times,
    code_eu054Codes
};

static const uint8_t code_eu055Codes[] = {
    0x80,
    0x00,
    0x00,
    0x20,
    0x92,
    0x49,
    0x00,
    0x02,
    0x40,
    0x04,
    0x90,
    0x09,
    0x2A,
    0xBA,
    0x00,
};
static const struct IrCode code_eu055Code = {
    freq_to_timerval(38462),
    38, // # of pairs
    3,  // # of bits per index
    code_na009Times,
    code_eu055Codes
};

static const uint16_t code_eu056Times[] = {
    112,
    107,
    113,
    107,
    677,
    2766,
};
static const uint8_t code_eu056Codes[] = {
    0x26,
};
static const struct IrCode code_eu056Code = {
    freq_to_timerval(38462),
    4, // # of pairs
    2, // # of bits per index
    code_eu056Times,
    code_eu056Codes
};

static const uint8_t code_eu058Codes[] = {
    0x80,
    0x00,
    0x00,
    0x24,
    0x10,
    0x49,
    0x00,
    0x82,
    0x00,
    0x04,
    0x10,
    0x49,
    0x2A,
    0xBA,
    0x00,
};
static const struct IrCode code_eu058Code = {
    freq_to_timerval(38462),
    38, // # of pairs
    3,  // # of bits per index
    code_na009Times,
    code_eu058Codes
};

static const uint16_t code_eu059Times[] = {
    310,
    613,
    310,
    614,
    622,
    8312,
};
static const uint8_t code_eu059Codes[] = {
    0x26,
};
static const struct IrCode code_eu059Code = {
    freq_to_timerval(41667),
    4, // # of pairs
    2, // # of bits per index
    code_eu059Times,
    code_eu059Codes
};

static const uint16_t code_eu060Times[] = {
    50,
    158,
    53,
    51,
    53,
    156,
    53,
    2180,
};
static const uint8_t code_eu060Codes[] = {
    0x25,
    0x59,
    0x9A,
    0x5A,
    0xE9,
    0x56,
    0x66,
    0x96,
    0xA0,
};
static const struct IrCode code_eu060Code = {
    freq_to_timerval(38462),
    34, // # of pairs
    2,  // # of bits per index
    code_eu060Times,
    code_eu060Codes
};

static const uint8_t code_eu061Codes[] = {
    0x10,
    0x92,
    0x54,
    0x24,
    0xB3,
    0x09,
    0x25,
    0x42,
    0x48,
};
static const struct IrCode code_eu061Code = {
    freq_to_timerval(35714),
    24, // # of pairs
    3,  // # of bits per index
    code_na005Times,
    code_eu061Codes
};

static const uint8_t code_eu062Codes[] = {
    0x25,
    0x99,
    0x9A,
    0x5A,
    0xE9,
    0x66,
    0x66,
    0x96,
    0xA0,
};
static const struct IrCode code_eu062Code = {
    freq_to_timerval(38462),
    34, // # of pairs
    2,  // # of bits per index
    code_eu060Times,
    code_eu062Codes
};

static const uint8_t code_eu063Codes[] = {
    0x80,
    0x00,
    0x00,
    0x24,
    0x90,
    0x41,
    0x00,
    0x82,
    0x00,
    0x04,
    0x10,
    0x49,
    0x2A,
    0xBA,
    0x00,
};
static const struct IrCode code_eu063Code = {
    freq_to_timerval(38462),
    38, // # of pairs
    3,  // # of bits per index
    code_na009Times,
    code_eu063Codes
};

static const uint16_t code_eu064Times[] = {
    47,
    267,
    50,
    55,
    50,
    110,
    50,
    265,
    50,
    2055,
    50,
    12117,
    100,
    57,
    100,
    112,
};
static const uint8_t code_eu064Codes[] = {
    0x04,
    0x92,
    0x49,
    0x26,
    0x32,
    0x51,
    0xCB,
    0xD6,
    0x4A,
    0x39,
    0x72,
};
static const struct IrCode code_eu064Code = {
    freq_to_timerval(30395),
    29, // # of pairs
    3,  // # of bits per index
    code_eu064Times,
    code_eu064Codes
};

static const uint16_t code_eu065Times[] = {
    47,
    267,
    50,
    55,
    50,
    110,
    50,
    265,
    50,
    2055,
    50,
    12117,
    100,
    112,
};
static const uint8_t code_eu065Codes[] = {
    0x04,
    0x92,
    0x49,
    0x26,
    0x32,
    0x4A,
    0x38,
    0x9A,
    0xC9,
    0x28,
    0xE2,
    0x48,
};
static const struct IrCode code_eu065Code = {
    freq_to_timerval(30303),
    31, // # of pairs
    3,  // # of bits per index
    code_eu065Times,
    code_eu065Codes
};

static const uint8_t code_eu066Codes[] = {
    0x84,
    0x82,
    0x00,
    0x04,
    0x82,
    0x00,
    0x00,
    0x82,
    0x00,
    0x04,
    0x10,
    0x49,
    0x2A,
    0x87,
    0x41,
};
static const struct IrCode code_eu066Code = {
    freq_to_timerval(38462),
    40, // # of pairs
    3,  // # of bits per index
    code_eu049Times,
    code_eu066Codes
};

static const uint16_t code_eu067Times[] = {
    94,
    473,
    94,
    728,
    102,
    1637,
};
static const uint8_t code_eu067Codes[] = {
    0x41,
    0x24,
    0x12,
};
static const struct IrCode code_eu067Code = {
    freq_to_timerval(38462),
    12, // # of pairs
    2,  // # of bits per index
    code_eu067Times,
    code_eu067Codes
};

static const uint16_t code_eu068Times[] = {
    49,
    263,
    50,
    54,
    50,
    108,
    50,
    263,
    50,
    2029,
    50,
    10199,
    100,
    110,
};
static const uint8_t code_eu068Codes[] = {
    0x04,
    0x92,
    0x49,
    0x26,
    0x34,
    0x49,
    0x38,
    0x9A,
    0xD1,
    0x24,
    0xE2,
    0x48,
};
static const struct IrCode code_eu068Code = {
    freq_to_timerval(38610),
    31, // # of pairs
    3,  // # of bits per index
    code_eu068Times,
    code_eu068Codes
};

static const uint16_t code_eu069Times[] = {
    4,
    499,
    4,
    750,
    4,
    4999,
};
static const uint8_t code_eu069Codes[] = {
    0x05,
    0x54,
    0x06,
    0x05,
    0x54,
    0x04,
};
static const struct IrCode code_eu069Code = {
    0,  // Non-pulsed code
    23, // # of pairs
    2,  // # of bits per index
    code_eu069Times,
    code_eu069Codes
};

static const uint8_t code_eu070Codes[] = {
    0x14,
    0x54,
    0x06,
    0x14,
    0x54,
    0x04,
};
static const struct IrCode code_eu070Code = {
    0,  // Non-pulsed code
    23, // # of pairs
    2,  // # of bits per index
    code_eu069Times,
    code_eu070Codes
};

static const uint16_t code_eu071Times[] = {
    14,
    491,
    14,
    743,
    14,
    4422,
};
static const uint8_t code_eu071Codes[] = {
    0x45,
    0x44,
    0x56,
    0x45,
    0x44,
    0x55,
};
static const struct IrCode code_eu071Code = {
    freq_to_timerval(38462),
    24, // # of pairs
    2,  // # of bits per index
    code_eu071Times,
    code_eu071Codes
};

static const uint16_t code_eu072Times[] = {
    5,
    568,
    5,
    854,
    5,
    4999,
};
static const uint8_t code_eu072Codes[] = {
    0x55,
    0x45,
    0x46,
    0x55,
    0x45,
    0x44,
};
static const struct IrCode code_eu072Code = {
    0,  // Non-pulsed code
    23, // # of pairs
    2,  // # of bits per index
    code_eu072Times,
    code_eu072Codes
};

static const uint8_t code_eu073Codes[] = {
    0x19,
    0x57,
    0x59,
    0x55,
};
static const struct IrCode code_eu073Code = {
    freq_to_timerval(34483),
    16, // # of pairs
    2,  // # of bits per index
    code_eu046Times,
    code_eu073Codes
};

static const uint8_t code_eu074Codes[] = {
    0x04,
    0x92,
    0x49,
    0x28,
    0xC6,
    0x49,
    0x24,
    0x92,
    0x51,
    0x80,
};
static const struct IrCode code_eu074Code = {
    freq_to_timerval(35714),
    26, // # of pairs
    3,  // # of bits per index
    code_na031Times,
    code_eu074Codes
};

static const uint16_t code_eu075Times[] = {
    6,
    566,
    6,
    851,
    6,
    5474,
};
static const uint8_t code_eu075Codes[] = {
    0x05,
    0x45,
    0x46,
    0x05,
    0x45,
    0x44,
};
static const struct IrCode code_eu075Code = {
    0,  // Non-pulsed code
    23, // # of pairs
    2,  // # of bits per index
    code_eu075Times,
    code_eu075Codes
};

static const uint16_t code_eu076Times[] = {
    14,
    843,
    16,
    555,
    16,
    841,
    16,
    4911,
};
static const uint8_t code_eu076Codes[] = {
    0x2A,
    0x9A,
    0x9B,
    0xAA,
    0x9A,
    0x9A,
};
static const struct IrCode code_eu076Code = {
    freq_to_timerval(38462),
    24, // # of pairs
    2,  // # of bits per index
    code_eu076Times,
    code_eu076Codes
};

static const uint8_t code_eu077Codes[] = {
    0x04,
    0x92,
    0x49,
    0x26,
    0x32,
    0x51,
    0xC8,
    0x9A,
    0xC9,
    0x47,
    0x22,
    0x48,
};
static const struct IrCode code_eu077Code = {
    freq_to_timerval(30303),
    31, // # of pairs
    3,  // # of bits per index
    code_eu028Times,
    code_eu077Codes
};

static const uint16_t code_eu078Times[] = {
    6,
    925,
    6,
    1339,
    6,
    2098,
    6,
    2787,
};
static const uint8_t code_eu078Codes[] = {
    0x90,
    0x0D,
    0x00,
};
static const struct IrCode code_eu078Code = {
    0,  // Non-pulsed code
    12, // # of pairs
    2,  // # of bits per index
    code_eu078Times,
    code_eu078Codes
};

static const uint16_t code_eu079Times[] = {
    53,
    59,
    53,
    170,
    53,
    4359,
    892,
    448,
    893,
    448,
};
static const uint8_t code_eu079Codes[] = {
    0x60, 0x00, 0x00, 0x24, 0x80, 0x09, 0x04, 0x92, 0x00, 0x00, 0x00, 0x49, 0x2A,
    0x00, 0x00, 0x00, 0x92, 0x00, 0x24, 0x12, 0x48, 0x00, 0x00, 0x01, 0x24, 0x80,
};
static const struct IrCode code_eu079Code = {
    freq_to_timerval(38462),
    68, // # of pairs
    3,  // # of bits per index
    code_eu079Times,
    code_eu079Codes
};

static const uint16_t code_eu080Times[] = {
    55,
    57,
    55,
    167,
    55,
    4416,
    895,
    448,
    897,
    447,
};
static const uint8_t code_eu080Codes[] = {
    0x60, 0x00, 0x00, 0x20, 0x10, 0x09, 0x04, 0x02, 0x01, 0x00, 0x90, 0x48, 0x2A,
    0x00, 0x00, 0x00, 0x80, 0x40, 0x24, 0x10, 0x08, 0x04, 0x02, 0x41, 0x20, 0x80,
};
static const struct IrCode code_eu080Code = {
    freq_to_timerval(38462),
    68, // # of pairs
    3,  // # of bits per index
    code_eu080Times,
    code_eu080Codes
};

static const uint16_t code_eu081Times[] = {
    26,
    185,
    27,
    80,
    27,
    185,
    27,
    4249,
};
static const uint8_t code_eu081Codes[] = {
    0x1A, 0x5A, 0x65, 0x67, 0x9A, 0x65, 0x9A, 0x9B, 0x9A, 0x5A,
    0x65, 0x67, 0x9A, 0x65, 0x9A, 0x9B, 0x9A, 0x5A, 0x65, 0x65,
};
static const struct IrCode code_eu081Code = {
    freq_to_timerval(38462),
    80, // # of pairs
    2,  // # of bits per index
    code_eu081Times,
    code_eu081Codes
};

static const uint16_t code_eu082Times[] = {
    51,
    56,
    51,
    162,
    51,
    2842,
    848,
    430,
    850,
    429,
};
static const uint8_t code_eu082Codes[] = {
    0x60, 0x82, 0x08, 0x24, 0x10, 0x41, 0x04, 0x82, 0x40, 0x00, 0x10, 0x09, 0x2A,
    0x02, 0x08, 0x20, 0x90, 0x41, 0x04, 0x12, 0x09, 0x00, 0x00, 0x40, 0x24, 0x80,
};
static const struct IrCode code_eu082Code = {
    freq_to_timerval(40000),
    68, // # of pairs
    3,  // # of bits per index
    code_eu082Times,
    code_eu082Codes
};

static const uint16_t code_eu083Times[] = {
    16,
    559,
    16,
    847,
    16,
    5900,
    17,
    559,
    17,
    847,
};
static const uint8_t code_eu083Codes[] = {
    0x0E,
    0x38,
    0x21,
    0x82,
    0x26,
    0x20,
    0x82,
    0x48,
    0x23,
};
static const struct IrCode code_eu083Code = {
    freq_to_timerval(33333),
    24, // # of pairs
    3,  // # of bits per index
    code_eu083Times,
    code_eu083Codes
};

static const uint16_t code_eu084Times[] = {
    16,
    484,
    16,
    738,
    16,
    739,
    16,
    4795,
};
static const uint8_t code_eu084Codes[] = {
    0x6A,
    0xA0,
    0x03,
    0xAA,
    0xA0,
    0x01,
};
static const struct IrCode code_eu084Code = {
    freq_to_timerval(38462),
    24, // # of pairs
    2,  // # of bits per index
    code_eu084Times,
    code_eu084Codes
};

static const uint16_t code_eu085Times[] = {
    48,
    52,
    48,
    160,
    48,
    400,
    48,
    2120,
    799,
    400,
};
static const uint8_t code_eu085Codes[] = {
    0x84,
    0x82,
    0x40,
    0x08,
    0x92,
    0x48,
    0x01,
    0xC2,
    0x41,
    0x20,
    0x04,
    0x49,
    0x24,
    0x00,
    0x40,
};
static const struct IrCode code_eu085Code = {
    freq_to_timerval(38462),
    38, // # of pairs
    3,  // # of bits per index
    code_eu085Times,
    code_eu085Codes
};

static const uint16_t code_eu086Times[] = {
    16,
    851,
    17,
    554,
    17,
    850,
    17,
    851,
    17,
    4847,
};
static const uint8_t code_eu086Codes[] = {
    0x45,
    0x86,
    0x5B,
    0x05,
    0xC6,
    0x5B,
    0x05,
    0xB0,
    0x42,
};
static const struct IrCode code_eu086Code = {
    freq_to_timerval(33333),
    24, // # of pairs
    3,  // # of bits per index
    code_eu086Times,
    code_eu086Codes
};

static const uint16_t code_eu087Times[] = {
    14,
    491,
    14,
    743,
    14,
    5126,
};
static const uint8_t code_eu087Codes[] = {
    0x55,
    0x50,
    0x02,
    0x55,
    0x50,
    0x01,
};
static const struct IrCode code_eu087Code = {
    freq_to_timerval(38462),
    24, // # of pairs
    2,  // # of bits per index
    code_eu087Times,
    code_eu087Codes
};

static const uint16_t code_eu088Times[] = {
    14,
    491,
    14,
    743,
    14,
    4874,
};
static const uint8_t code_eu088Codes[] = {
    0x45,
    0x54,
    0x42,
    0x45,
    0x54,
    0x41,
};
static const struct IrCode code_eu088Code = {
    freq_to_timerval(38462),
    24, // # of pairs
    2,  // # of bits per index
    code_eu088Times,
    code_eu088Codes
};

static const uint8_t code_eu089Codes[] = {
    0x84,
    0x10,
    0x40,
    0x08,
    0x82,
    0x08,
    0x01,
    0xC2,
    0x08,
    0x20,
    0x04,
    0x41,
    0x04,
    0x00,
    0x40,
};
static const struct IrCode code_eu089Code = {
    freq_to_timerval(38462),
    38, // # of pairs
    3,  // # of bits per index
    code_na021Times,
    code_eu089Codes
};

static const uint16_t code_eu090Times[] = {
    3,
    9,
    3,
    19,
    3,
    29,
    3,
    39,
    3,
    9968,
};
static const uint8_t code_eu090Codes[] = {
    0x60,
    0x00,
    0x88,
    0x00,
    0x02,
    0xE3,
    0x00,
    0x04,
    0x40,
    0x00,
    0x16,
};
static const struct IrCode code_eu090Code = {
    0,  // Non-pulsed code
    29, // # of pairs
    3,  // # of bits per index
    code_eu090Times,
    code_eu090Codes
};

static const uint16_t code_eu091Times[] = {
    15,
    138,
    15,
    446,
    15,
    605,
    15,
    6565,
};
static const uint8_t code_eu091Codes[] = {
    0x80,
    0x01,
    0x00,
    0x2E,
    0x00,
    0x04,
    0x00,
    0xA0,
};
static const struct IrCode code_eu091Code = {
    freq_to_timerval(38462),
    30, // # of pairs
    2,  // # of bits per index
    code_eu091Times,
    code_eu091Codes
};

static const uint16_t code_eu092Times[] = {
    48,
    50,
    48,
    148,
    48,
    149,
    48,
    1424,
};
static const uint8_t code_eu092Codes[] = {
    0x48,
    0x80,
    0x0E,
    0x22,
    0x00,
    0x10,
};
static const struct IrCode code_eu092Code = {
    freq_to_timerval(40000),
    22, // # of pairs
    2,  // # of bits per index
    code_eu092Times,
    code_eu092Codes
};

static const uint16_t code_eu093Times[] = {
    87,
    639,
    88,
    275,
    88,
    639,
};
static const uint8_t code_eu093Codes[] = {
    0x15,
    0x9A,
    0x94,
};
static const struct IrCode code_eu093Code = {
    freq_to_timerval(35714),
    11, // # of pairs
    2,  // # of bits per index
    code_eu093Times,
    code_eu093Codes
};

static const uint16_t code_eu094Times[] = {
    3,
    8,
    3,
    18,
    3,
    24,
    3,
    38,
    3,
    9969,
};
static const uint8_t code_eu094Codes[] = {
    0x60,
    0x80,
    0x88,
    0x00,
    0x00,
    0xE3,
    0x04,
    0x04,
    0x40,
    0x00,
    0x06,
};
static const struct IrCode code_eu094Code = {
    0,  // Non-pulsed code
    29, // # of pairs
    3,  // # of bits per index
    code_eu094Times,
    code_eu094Codes
};

static const uint8_t code_eu095Codes[] = {
    0x2A,
    0xAB,
    0x6A,
    0xAA,
};
static const struct IrCode code_eu095Code = {
    freq_to_timerval(34483),
    16, // # of pairs
    2,  // # of bits per index
    code_eu046Times,
    code_eu095Codes
};

static const uint16_t code_eu096Times[] = {
    13,
    608,
    14,
    141,
    14,
    296,
    14,
    451,
    14,
    606,
    14,
    608,
    14,
    6207,
};
static const uint8_t code_eu096Codes[] = {
    0x04,
    0x94,
    0x4B,
    0x24,
    0x95,
    0x35,
    0x24,
    0xA2,
    0x59,
    0x24,
    0xA8,
    0x40,
};
static const struct IrCode code_eu096Code = {
    freq_to_timerval(38462),
    30, // # of pairs
    3,  // # of bits per index
    code_eu096Times,
    code_eu096Codes
};

static const uint8_t code_eu097Codes[] = {
    0x19,
    0xAB,
    0x59,
    0xA9,
};
static const struct IrCode code_eu097Code = {
    freq_to_timerval(34483),
    16, // # of pairs
    2,  // # of bits per index
    code_eu046Times,
    code_eu097Codes
};

static const uint16_t code_eu098Times[] = {
    3,
    8,
    3,
    18,
    3,
    28,
    3,
    12731,
};
static const uint8_t code_eu098Codes[] = {
    0x80,
    0x01,
    0x00,
    0xB8,
    0x55,
    0x10,
    0x08,
};
static const struct IrCode code_eu098Code = {
    0,  // Non-pulsed code
    27, // # of pairs
    2,  // # of bits per index
    code_eu098Times,
    code_eu098Codes
};

static const uint16_t code_eu099Times[] = {
    46,
    53,
    46,
    106,
    46,
    260,
    46,
    1502,
    46,
    10962,
    93,
    53,
    93,
    106,
};
static const uint8_t code_eu099Codes[] = {
    0x46,
    0x80,
    0x00,
    0x00,
    0x00,
    0x03,
    0x44,
    0x52,
    0x00,
    0x00,
    0x0C,
    0x22,
    0x22,
    0x90,
    0x00,
    0x00,
    0x60,
    0x80,
};
static const struct IrCode code_eu099Code = {
    freq_to_timerval(35714),
    46, // # of pairs
    3,  // # of bits per index
    code_eu099Times,
    code_eu099Codes
};

static const uint8_t code_eu100Codes[] = {
    0x80,
    0x04,
    0x00,
    0xB8,
    0x55,
    0x40,
    0x08,
};
static const struct IrCode code_eu100Code = {
    0,  // Non-pulsed code
    27, // # of pairs
    2,  // # of bits per index
    code_eu098Times,
    code_eu100Codes
};

static const uint16_t code_eu101Times[] = {
    14,
    491,
    14,
    743,
    14,
    4674,
};
static const uint8_t code_eu101Codes[] = {
    0x55,
    0x50,
    0x06,
    0x55,
    0x50,
    0x05,
};
static const struct IrCode code_eu101Code = {
    freq_to_timerval(38462),
    24, // # of pairs
    2,  // # of bits per index
    code_eu101Times,
    code_eu101Codes
};

static const uint8_t code_eu102Codes[] = {
    0x45,
    0x54,
    0x02,
    0x45,
    0x54,
    0x01,
};
static const struct IrCode code_eu102Code = {
    freq_to_timerval(38462),
    24, // # of pairs
    2,  // # of bits per index
    code_eu087Times,
    code_eu102Codes
};

static const uint16_t code_eu103Times[] = {
    44,
    815,
    45,
    528,
    45,
    815,
    45,
    5000,
};
static const uint8_t code_eu103Codes[] = {
    0x29,
    0x9A,
    0x9B,
    0xA9,
    0x9A,
    0x9A,
};
static const struct IrCode code_eu103Code = {
    freq_to_timerval(34483),
    24, // # of pairs
    2,  // # of bits per index
    code_eu103Times,
    code_eu103Codes
};

static const uint16_t code_eu104Times[] = {
    14,
    491,
    14,
    743,
    14,
    5881,
};
static const uint8_t code_eu104Codes[] = {
    0x44,
    0x40,
    0x02,
    0x44,
    0x40,
    0x01,
};
static const struct IrCode code_eu104Code = {
    freq_to_timerval(38462),
    24, // # of pairs
    2,  // # of bits per index
    code_eu104Times,
    code_eu104Codes
};

static const uint8_t code_eu105Codes[] = {
    0x84,
    0x10,
    0x00,
    0x20,
    0x90,
    0x01,
    0x00,
    0x80,
    0x40,
    0x04,
    0x12,
    0x09,
    0x2A,
    0xBA,
    0x40,
};
static const struct IrCode code_eu105Code = {
    freq_to_timerval(38610),
    38, // # of pairs
    3,  // # of bits per index
    code_na009Times,
    code_eu105Codes
};

static const uint16_t code_eu106Times[] = {
    48,
    246,
    50,
    47,
    50,
    94,
    50,
    245,
    50,
    1488,
    50,
    10970,
    100,
    47,
    100,
    94,
};
static const uint8_t code_eu106Codes[] = {
    0x0B, 0x12, 0x49, 0x24, 0x92, 0x49, 0x8D, 0x1C, 0x89, 0x27, 0xFC, 0xAB,
    0x47, 0x22, 0x49, 0xFF, 0x2A, 0xD1, 0xC8, 0x92, 0x7F, 0xC9, 0x00,
};
static const struct IrCode code_eu106Code = {
    freq_to_timerval(38462),
    59, // # of pairs
    3,  // # of bits per index
    code_eu106Times,
    code_eu106Codes
};

static const uint16_t code_eu107Times[] = {
    16,
    847,
    16,
    5900,
    17,
    559,
    17,
    846,
    17,
    847,
};
static const uint8_t code_eu107Codes[] = {
    0x62,
    0x08,
    0xA0,
    0x8A,
    0x19,
    0x04,
    0x08,
    0x40,
    0x83,
};
static const struct IrCode code_eu107Code = {
    freq_to_timerval(33333),
    24, // # of pairs
    3,  // # of bits per index
    code_eu107Times,
    code_eu107Codes
};

static const uint16_t code_eu108Times[] = {
    14,
    491,
    14,
    743,
    14,
    4622,
};
static const uint8_t code_eu108Codes[] = {
    0x45,
    0x54,
    0x16,
    0x45,
    0x54,
    0x15,
};
static const struct IrCode code_eu108Code = {
    freq_to_timerval(38462),
    24, // # of pairs
    2,  // # of bits per index
    code_eu108Times,
    code_eu108Codes
};

static const uint16_t code_eu109Times[] = {
    24,
    185,
    27,
    78,
    27,
    183,
    27,
    1542,
};
static const uint8_t code_eu109Codes[] = {
    0x19,
    0x95,
    0x5E,
    0x66,
    0x55,
    0x50,
};
static const struct IrCode code_eu109Code = {
    freq_to_timerval(38462),
    22, // # of pairs
    2,  // # of bits per index
    code_eu109Times,
    code_eu109Codes
};

static const uint16_t code_eu110Times[] = {
    56,
    55,
    56,
    168,
    56,
    4850,
    447,
    453,
    448,
    453,
};
static const uint8_t code_eu110Codes[] = {
    0x64, 0x10, 0x00, 0x04, 0x10, 0x00, 0x00, 0x80, 0x00, 0x04, 0x12, 0x49, 0x2A,
    0x10, 0x40, 0x00, 0x10, 0x40, 0x00, 0x02, 0x00, 0x00, 0x10, 0x49, 0x24, 0x90,
};
static const struct IrCode code_eu110Code = {
    freq_to_timerval(38462),
    68, // # of pairs
    3,  // # of bits per index
    code_eu110Times,
    code_eu110Codes
};

static const uint16_t code_eu111Times[] = {
    49,
    52,
    49,
    250,
    49,
    252,
    49,
    2377,
    49,
    12009,
    100,
    52,
    100,
    102,
};
static const uint8_t code_eu111Codes[] = {
    0x22,
    0x80,
    0x1A,
    0x18,
    0x01,
    0x10,
    0xC0,
    0x02,
};
static const struct IrCode code_eu111Code = {
    freq_to_timerval(31250),
    21, // # of pairs
    3,  // # of bits per index
    code_eu111Times,
    code_eu111Codes
};

static const uint16_t code_eu112Times[] = {
    55,
    55,
    55,
    167,
    55,
    5023,
    55,
    9506,
    448,
    445,
    450,
    444,
};
static const uint8_t code_eu112Codes[] = {
    0x80,
    0x02,
    0x00,
    0x00,
    0x02,
    0x00,
    0x04,
    0x92,
    0x00,
    0x00,
    0x00,
    0x49,
    0x2A,
    0x97,
    0x48,
};
static const struct IrCode code_eu112Code = {
    freq_to_timerval(38462),
    40, // # of pairs
    3,  // # of bits per index
    code_eu112Times,
    code_eu112Codes
};

static const uint8_t code_eu113Codes[] = {
    0x46,
    0x80,
    0x23,
    0x34,
    0x00,
    0x80,
};
static const struct IrCode code_eu113Code = {
    freq_to_timerval(31250),
    14, // # of pairs
    3,  // # of bits per index
    code_eu054Times,
    code_eu113Codes
};

static const uint8_t code_eu114Codes[] = {
    0x04,
    0x92,
    0x49,
    0x26,
    0x34,
    0x71,
    0x44,
    0x9A,
    0xD1,
    0xC5,
    0x12,
    0x48,
};
static const struct IrCode code_eu114Code = {
    freq_to_timerval(30303),
    31, // # of pairs
    3,  // # of bits per index
    code_eu028Times,
    code_eu114Codes
};

static const uint16_t code_eu115Times[] = {
    48,
    98,
    48,
    196,
    97,
    836,
    395,
    388,
    1931,
    389,
};
static const uint8_t code_eu115Codes[] = {
    0x84, 0x92, 0x01, 0x24, 0x12, 0x00, 0x04, 0x80, 0x08, 0x09, 0x92, 0x48, 0x04, 0x90, 0x48,
    0x00, 0x12, 0x00, 0x20, 0x26, 0x49, 0x20, 0x12, 0x41, 0x20, 0x00, 0x48, 0x00, 0x82,
};
static const struct IrCode code_eu115Code = {
    freq_to_timerval(58824),
    77, // # of pairs
    3,  // # of bits per index
    code_eu115Times,
    code_eu115Codes
};

static const uint16_t code_eu116Times[] = {
    3,
    9,
    3,
    31,
    3,
    42,
    3,
    10957,
};
static const uint8_t code_eu116Codes[] = {
    0x80,
    0x01,
    0x00,
    0x2E,
    0x00,
    0x04,
    0x00,
    0x80,
};
static const struct IrCode code_eu116Code = {
    0,  // Non-pulsed code
    29, // # of pairs
    2,  // # of bits per index
    code_eu116Times,
    code_eu116Codes
};

static const uint16_t code_eu117Times[] = {
    49,
    53,
    49,
    262,
    49,
    264,
    49,
    8030,
    100,
    103,
};
static const uint8_t code_eu117Codes[] = {
    0x22,
    0x00,
    0x1A,
    0x10,
    0x00,
    0x40,
};
static const struct IrCode code_eu117Code = {
    freq_to_timerval(31250),
    14, // # of pairs
    3,  // # of bits per index
    code_eu117Times,
    code_eu117Codes
};

static const uint16_t code_eu118Times[] = {
    44,
    815,
    45,
    528,
    45,
    815,
    45,
    4713,
};
static const uint8_t code_eu118Codes[] = {
    0x2A,
    0x9A,
    0x9B,
    0xAA,
    0x9A,
    0x9A,
};
static const struct IrCode code_eu118Code = {
    freq_to_timerval(34483),
    24, // # of pairs
    2,  // # of bits per index
    code_eu118Times,
    code_eu118Codes
};

static const uint16_t code_eu119Times[] = {
    14,
    491,
    14,
    743,
    14,
    5430,
};
static const uint8_t code_eu119Codes[] = {
    0x44,
    0x44,
    0x02,
    0x44,
    0x44,
    0x01,
};
static const struct IrCode code_eu119Code = {
    freq_to_timerval(38462),
    24, // # of pairs
    2,  // # of bits per index
    code_eu119Times,
    code_eu119Codes
};

static const uint16_t code_eu120Times[] = {
    19,
    78,
    21,
    27,
    21,
    77,
    21,
    3785,
    22,
    0,
};
static const uint8_t code_eu120Codes[] = {
    0x09, 0x24, 0x92, 0x49, 0x12, 0x4A, 0x24, 0x92, 0x49, 0x24, 0x92, 0x49, 0x24, 0x94, 0x89, 0x69,
    0x24, 0x92, 0x49, 0x22, 0x49, 0x44, 0x92, 0x49, 0x24, 0x92, 0x49, 0x24, 0x92, 0x91, 0x30,
};
static const struct IrCode code_eu120Code = {
    freq_to_timerval(38462),
    82, // # of pairs
    3,  // # of bits per index
    code_eu120Times,
    code_eu120Codes
};

static const uint8_t code_eu121Codes[] = {
    0x64, 0x00, 0x09, 0x24, 0x00, 0x09, 0x24, 0x00, 0x09, 0x2A,
    0x10, 0x00, 0x24, 0x90, 0x00, 0x24, 0x90, 0x00, 0x24, 0x90,
};
static const struct IrCode code_eu121Code = {
    freq_to_timerval(38462),
    52, // # of pairs
    3,  // # of bits per index
    code_eu051Times,
    code_eu121Codes
};

static const uint8_t code_eu122Codes[] = {
    0x04, 0xA4, 0x92, 0x49, 0x22, 0x49, 0x48, 0x92, 0x49, 0x24, 0x92, 0x49, 0x24, 0x94, 0x89, 0x68,
    0x94, 0x92, 0x49, 0x24, 0x49, 0x29, 0x12, 0x49, 0x24, 0x92, 0x49, 0x24, 0x92, 0x91, 0x30,
};
static const struct IrCode code_eu122Code = {
    freq_to_timerval(38462),
    82, // # of pairs
    3,  // # of bits per index
    code_eu120Times,
    code_eu122Codes
};

static const uint16_t code_eu123Times[] = {
    13,
    490,
    13,
    741,
    13,
    742,
    13,
    5443,
};
static const uint8_t code_eu123Codes[] = {
    0x6A,
    0xA0,
    0x0B,
    0xAA,
    0xA0,
    0x09,
};
static const struct IrCode code_eu123Code = {
    freq_to_timerval(40000),
    24, // # of pairs
    2,  // # of bits per index
    code_eu123Times,
    code_eu123Codes
};

static const uint16_t code_eu124Times[] = {
    50,
    54,
    50,
    158,
    50,
    407,
    50,
    2153,
    843,
    407,
};
static const uint8_t code_eu124Codes[] = {
    0x80,
    0x10,
    0x40,
    0x08,
    0x92,
    0x48,
    0x01,
    0xC0,
    0x08,
    0x20,
    0x04,
    0x49,
    0x24,
    0x00,
    0x00,
};
static const struct IrCode code_eu124Code = {
    freq_to_timerval(38462),
    38, // # of pairs
    3,  // # of bits per index
    code_eu124Times,
    code_eu124Codes
};

static const uint16_t code_eu125Times[] = {
    55,
    56,
    55,
    168,
    55,
    3929,
    56,
    0,
    882,
    454,
    884,
    452,
};
static const uint8_t code_eu125Codes[] = {
    0x84, 0x80, 0x00, 0x20, 0x82, 0x49, 0x00, 0x02, 0x00, 0x04, 0x90, 0x49, 0x2A,
    0x92, 0x00, 0x00, 0x82, 0x09, 0x24, 0x00, 0x08, 0x00, 0x12, 0x41, 0x24, 0xB0,
};
static const struct IrCode code_eu125Code = {
    freq_to_timerval(38462),
    68, // # of pairs
    3,  // # of bits per index
    code_eu125Times,
    code_eu125Codes
};

static const uint8_t code_eu126Codes[] = {
    0xA0,
    0x00,
    0x00,
    0x04,
    0x92,
    0x49,
    0x20,
    0x00,
    0x00,
    0x04,
    0x92,
    0x49,
    0x2B,
    0x3D,
    0x00,
};
static const struct IrCode code_eu126Code = {
    freq_to_timerval(38462),
    38, // # of pairs
    3,  // # of bits per index
    code_na004Times,
    code_eu126Codes
};

static const uint8_t code_eu127Codes[] = {
    0x44,
    0x40,
    0x56,
    0x44,
    0x40,
    0x55,
};
static const struct IrCode code_eu127Code = {
    freq_to_timerval(38462),
    24, // # of pairs
    2,  // # of bits per index
    code_eu087Times,
    code_eu127Codes
};

static const uint16_t code_eu128Times[] = {
    152,
    471,
    154,
    156,
    154,
    469,
    154,
    782,
    154,
    2947,
};
static const uint8_t code_eu128Codes[] = {
    0x05,
    0xC4,
    0x59,
};
static const struct IrCode code_eu128Code = {
    freq_to_timerval(41667),
    8, // # of pairs
    3, // # of bits per index
    code_eu128Times,
    code_eu128Codes
};

static const uint16_t code_eu129Times[] = {
    50,
    50,
    50,
    99,
    50,
    251,
    50,
    252,
    50,
    1449,
    50,
    11014,
    102,
    49,
    102,
    98,
};
static const uint8_t code_eu129Codes[] = {
    0x47,
    0x00,
    0x00,
    0x00,
    0x00,
    0x00,
    0x8C,
    0x8C,
    0x40,
    0x03,
    0xF1,
    0xEB,
    0x23,
    0x10,
    0x00,
    0xFC,
    0x74,
};
static const struct IrCode code_eu129Code = {
    freq_to_timerval(38462),
    45, // # of pairs
    3,  // # of bits per index
    code_eu129Times,
    code_eu129Codes
};

static const uint8_t code_eu130Codes[] = {
    0x47,
    0x00,
    0x00,
    0x00,
    0x00,
    0x00,
    0x8C,
    0x8C,
    0x40,
    0x03,
    0xE3,
    0xEB,
    0x23,
    0x10,
    0x00,
    0xF8,
    0xF4,
};
static const struct IrCode code_eu130Code = {
    freq_to_timerval(38462),
    45, // # of pairs
    3,  // # of bits per index
    code_eu129Times,
    code_eu130Codes
};

static const uint16_t code_eu131Times[] = {
    14,
    491,
    14,
    743,
    14,
    4170,
};
static const uint8_t code_eu131Codes[] = {
    0x55,
    0x55,
    0x42,
    0x55,
    0x55,
    0x41,
};
static const struct IrCode code_eu131Code = {
    freq_to_timerval(38462),
    24, // # of pairs
    2,  // # of bits per index
    code_eu131Times,
    code_eu131Codes
};

static const uint8_t code_eu132Codes[] = {
    0x05,
    0x50,
    0x06,
    0x05,
    0x50,
    0x04,
};
static const struct IrCode code_eu132Code = {
    0,  // Non-pulsed code
    23, // # of pairs
    2,  // # of bits per index
    code_eu069Times,
    code_eu132Codes
};

static const uint8_t code_eu133Codes[] = {
    0x55,
    0x54,
    0x12,
    0x55,
    0x54,
    0x11,
};
static const struct IrCode code_eu133Code = {
    freq_to_timerval(38462),
    24, // # of pairs
    2,  // # of bits per index
    code_eu071Times,
    code_eu133Codes
};

static const uint16_t code_eu134Times[] = {
    13,
    490,
    13,
    741,
    13,
    742,
    13,
    5939,
};
static const uint8_t code_eu134Codes[] = {
    0x40,
    0x0A,
    0x83,
    0x80,
    0x0A,
    0x81,
};
static const struct IrCode code_eu134Code = {
    freq_to_timerval(40000),
    24, // # of pairs
    2,  // # of bits per index
    code_eu134Times,
    code_eu134Codes
};

static const uint16_t code_eu135Times[] = {
    6,
    566,
    6,
    851,
    6,
    5188,
};
static const uint8_t code_eu135Codes[] = {
    0x54,
    0x45,
    0x46,
    0x54,
    0x45,
    0x44,
};
static const struct IrCode code_eu135Code = {
    0,  // Non-pulsed code
    23, // # of pairs
    2,  // # of bits per index
    code_eu135Times,
    code_eu135Codes
};

static const uint8_t code_eu136Codes[] = {
    0xA0,
    0x00,
    0x00,
    0x04,
    0x92,
    0x49,
    0x24,
    0x00,
    0x00,
    0x00,
    0x92,
    0x49,
    0x2B,
    0x3D,
    0x00,
};
static const struct IrCode code_eu136Code = {
    freq_to_timerval(38462),
    38, // # of pairs
    3,  // # of bits per index
    code_na004Times,
    code_eu136Codes
};

static const uint16_t code_eu137Times[] = {
    86,
    91,
    87,
    90,
    87,
    180,
    87,
    8868,
    88,
    0,
    174,
    90,
};
static const uint8_t code_eu137Codes[] = {
    0x14,
    0x95,
    0x4A,
    0x35,
    0x9A,
    0x4A,
    0xA5,
    0x1B,
    0x00,
};
static const struct IrCode code_eu137Code = {
    freq_to_timerval(35714),
    22, // # of pairs
    3,  // # of bits per index
    code_eu137Times,
    code_eu137Codes
};

static const uint16_t code_eu138Times[] = {
    4,
    1036,
    4,
    1507,
    4,
    3005,
};
static const uint8_t code_eu138Codes[] = {
    0x05,
    0x60,
    0x54,
};
static const struct IrCode code_eu138Code = {
    0,  // Non-pulsed code
    11, // # of pairs
    2,  // # of bits per index
    code_eu138Times,
    code_eu138Codes
};

static const uint16_t code_eu139Times[] = {
    0,
    0,
    14,
    141,
    14,
    452,
    14,
    607,
    14,
    6310,
};
static const uint8_t code_eu139Codes[] = {
    0x64,
    0x92,
    0x4A,
    0x24,
    0x92,
    0xE3,
    0x24,
    0x92,
    0x51,
    0x24,
    0x96,
    0x00,
};
static const struct IrCode code_eu139Code = {
    0,  // Non-pulsed code
    30, // # of pairs
    3,  // # of bits per index
    code_eu139Times,
    code_eu139Codes
};

static const uint16_t code_eu140Times[] = {
    448,
    448,
    56,
    168,
    56,
    56,
    56,
    4526,
};
static const uint8_t code_eu140Codes[] = {
    0x15,
    0xAA,
    0x95,
    0xAA,
    0xAA,
    0x5A,
    0x55,
    0xA5,
    0xB1,
    0x5A,
    0xA9,
    0x5A,
    0xAA,
    0xA5,
    0xA5,
    0x5A,
    0x5B,
};
static const struct IrCode code_eu140Code = {
    freq_to_timerval(38462),
    68, // # of pairs
    2,  // # of bits per index
    code_eu140Times,
    code_eu140Codes
};

static const IrCode *const NApowerCodes[] = {
    &code_na000Code, &code_na001Code, &code_na002Code, &code_na003Code, &code_na004Code, &code_na005Code,
    &code_na006Code, &code_na007Code, &code_na008Code, &code_na009Code, &code_na010Code, &code_na011Code,
    &code_na012Code, &code_na013Code, &code_na014Code, &code_na015Code, &code_na016Code, &code_na017Code,
    &code_na018Code, &code_na019Code, &code_na020Code, &code_na021Code, &code_na022Code, &code_na023Code,
    &code_na024Code, &code_na025Code, &code_na026Code, &code_na027Code, &code_na028Code, &code_na029Code,
    &code_na030Code, &code_na031Code, &code_na032Code, &code_na033Code, &code_na034Code, &code_na035Code,
    &code_na036Code, &code_na037Code, &code_na038Code, &code_na039Code, &code_na040Code, &code_na041Code,
    &code_na042Code, &code_na043Code, &code_na044Code, &code_na045Code, &code_na046Code, &code_na047Code,
    &code_na048Code, &code_na049Code, &code_na050Code, &code_na051Code, &code_na052Code, &code_na053Code,
    &code_na054Code, &code_na055Code, &code_na056Code, &code_na057Code, &code_na058Code, &code_na059Code,
    &code_na060Code, &code_na061Code, &code_na062Code, &code_na063Code, &code_na064Code, &code_na065Code,
    &code_na066Code, &code_na067Code, &code_na068Code, &code_na069Code, &code_na070Code, &code_na071Code,
    &code_na072Code, &code_na073Code, &code_na074Code, &code_na075Code, &code_na076Code, &code_na077Code,
    &code_na078Code, &code_na079Code, &code_na080Code, &code_na081Code, &code_na082Code, &code_na083Code,
    &code_na084Code, &code_na085Code, &code_na086Code, &code_na087Code, &code_na088Code, &code_na089Code,
    &code_na090Code, &code_na091Code, &code_na092Code, &code_na093Code, &code_na094Code, &code_na095Code,
    &code_na096Code, &code_na097Code, &code_na098Code, &code_na099Code, &code_na100Code, &code_na101Code,
    &code_na102Code, &code_na103Code, &code_na104Code, &code_na105Code, &code_na106Code, &code_na107Code,
    &code_na108Code, &code_na109Code, &code_na110Code, &code_na111Code, &code_na112Code, &code_na113Code,
    &code_na114Code, &code_na115Code, &code_na116Code, &code_na117Code, &code_na118Code, &code_na119Code,
    &code_na120Code, &code_na121Code, &code_na122Code, &code_na123Code, &code_na124Code, &code_na125Code,
    &code_na126Code, &code_na127Code, &code_na128Code, &code_na129Code, &code_na130Code, &code_na131Code,
    &code_na132Code, &code_na133Code, &code_na134Code, &code_na135Code, &code_na136Code,
};

static const uint8_t num_NAcodes = sizeof(NApowerCodes) / sizeof(NApowerCodes[0]);

static const IrCode *const EUpowerCodes[] = {
    &code_eu000Code,
    &code_eu001Code,
    &code_eu002Code,
    &code_na000Code,
    &code_eu004Code,
    &code_eu005Code,
    &code_eu006Code,
    &code_eu007Code,
    &code_eu008Code,
    &code_na005Code,
    &code_na004Code,
    &code_eu011Code,
    &code_eu012Code,
    &code_eu013Code,
    &code_na021Code,
    &code_eu015Code,
    &code_eu016Code,
    &code_eu017Code,
    &code_eu018Code,
    &code_eu019Code,
    &code_eu020Code,
    &code_eu021Code,
    &code_eu022Code,
    &code_na022Code,
    &code_eu024Code,
    &code_eu025Code,
    &code_eu026Code,
    &code_eu140Code,
    &code_eu027Code,
    &code_eu028Code,
    &code_eu029Code,
    &code_eu030Code,
    &code_eu031Code,
    &code_eu032Code,
    &code_eu033Code,
    &code_eu034Code,
    &code_eu036Code,
    &code_eu037Code,
    &code_eu038Code,
    &code_eu039Code,
    &code_eu040Code,
    &code_eu041Code,
    &code_eu042Code,
    &code_eu043Code,
    &code_eu044Code,
    &code_eu045Code,
    &code_eu046Code,
    &code_eu047Code,
    &code_eu048Code,
    &code_eu049Code,
    &code_eu050Code,
    &code_eu051Code,
    &code_eu052Code,
    &code_eu053Code,
    &code_eu054Code,
    &code_eu055Code,
    &code_eu056Code,
    &code_eu058Code,
    &code_eu059Code,
    &code_eu060Code,
    &code_eu061Code,
    &code_eu062Code,
    &code_eu063Code,
    &code_eu064Code,
    &code_eu065Code,
    &code_eu066Code,
    &code_eu067Code,
    &code_eu068Code,
    &code_eu069Code,
    &code_eu070Code,
    &code_eu071Code,
    &code_eu072Code,
    &code_eu073Code,
    &code_eu074Code,
    &code_eu075Code,
    &code_eu076Code,
    &code_eu077Code,
    &code_eu078Code,
    &code_eu079Code,
    &code_eu080Code,
    &code_eu081Code,
    &code_eu082Code,
    &code_eu083Code,
    &code_eu084Code,
    &code_eu085Code,
    &code_eu086Code,
    &code_eu087Code,
    &code_eu088Code,
    &code_eu089Code,
    &code_eu090Code,
    &code_eu091Code,
    &code_eu092Code,
    &code_eu093Code,
    &code_eu094Code,
    &code_eu095Code,
    &code_eu096Code,
    &code_eu097Code,
    &code_eu098Code,
    &code_eu099Code,
    &code_eu100Code,
    &code_eu101Code,
    &code_eu102Code,
    &code_eu103Code,
    &code_eu104Code,
    &code_eu105Code,
    &code_eu106Code,
    &code_eu107Code,
    &code_eu108Code,
    &code_eu109Code,
    &code_eu110Code,
    &code_eu111Code,
    &code_eu112Code,
    &code_eu113Code,
    &code_eu114Code,
    &code_eu115Code,
    &code_eu116Code,
    &code_eu117Code,
    &code_eu118Code,
    &code_eu119Code,
    &code_eu120Code,
    &code_eu121Code,
    &code_eu122Code,
    &code_eu123Code,
    &code_eu124Code,
    &code_eu125Code,
    &code_eu126Code,
    &code_eu127Code,
    &code_eu128Code,
    &code_eu129Code,
    &code_eu130Code,
    &code_eu131Code,
    &code_eu132Code,
    &code_eu133Code,
    &code_eu134Code,
    &code_eu135Code,
    &code_eu136Code,
    &code_eu137Code,
    &code_eu138Code,
    &code_eu139Code,
};

static const uint8_t num_EUcodes = sizeof(EUpowerCodes) / sizeof(EUpowerCodes[0]);

// ===== UNIVERSAL POWER CODES =====

// ----- PARSED PROTOCOLS -----

// Samsung universal power code
static const uint16_t code_universal_samsungTimes[] = {
    50, 100, 50, 200, 50, 800, 400, 400,
};
static const uint8_t code_universal_samsungCodes[] = {
    0xD5, 0x41, 0x11, 0x00, 0x14, 0x44, 0x6D, 0x54, 0x11, 0x10, 0x01, 0x44, 0x45,
};
static const struct IrCode code_universal_samsungCode = {
    freq_to_timerval(57143), 52, 2, code_universal_samsungTimes, code_universal_samsungCodes
};

// Grundig universal power code
static const uint16_t code_universal_grundigTimes[] = {
    43, 47, 43, 91, 43, 8324, 88, 47, 133, 133, 264, 90, 264, 91,
};
static const uint8_t code_universal_grundigCodes[] = {
    0xA4, 0x08, 0x00, 0x00, 0x00, 0x00, 0x64, 0x2C, 0x40, 0x80, 0x00, 0x00, 0x00, 0x06, 0x41,
};
static const struct IrCode code_universal_grundigCode = {
    freq_to_timerval(35714), 40, 3, code_universal_grundigTimes, code_universal_grundigCodes
};

// LG universal power code
static const uint16_t code_universal_lgTimes[] = {
    43, 47, 43, 91, 43, 8324, 88, 47, 133, 133, 264, 90, 264, 91,
};
static const uint8_t code_universal_lgCodes[] = {
    0xA4, 0x08, 0x00, 0x00, 0x00, 0x00, 0x64, 0x2C, 0x40, 0x80, 0x00, 0x00, 0x00, 0x06, 0x41,
};
static const struct IrCode code_universal_lgCode = {
    freq_to_timerval(35714), 40, 3, code_universal_lgTimes, code_universal_lgCodes
};

// Sony universal power code
static const uint16_t code_universal_sonyTimes[] = {
    88, 90, 88, 91, 88, 181, 88, 8976, 177, 91,
};
static const uint8_t code_universal_sonyCodes[] = {
    0x10, 0x92, 0x49, 0x46, 0x33, 0x09, 0x24, 0x94, 0x60,
};
static const struct IrCode code_universal_sonyCode = {
    freq_to_timerval(35714), 24, 3, code_universal_sonyTimes, code_universal_sonyCodes
};

// Telefunken universal power code
static const uint16_t code_universal_telefunkenTimes[] = {
    43, 47, 43, 91, 43, 8324, 88, 47, 133, 133, 264, 90, 264, 91,
};
static const uint8_t code_universal_telefunkenCodes[] = {
    0xA4, 0x08, 0x00, 0x00, 0x00, 0x00, 0x64, 0x2C, 0x40, 0x80, 0x00, 0x00, 0x00, 0x06, 0x41,
};
static const struct IrCode code_universal_telefunkenCode = {
    freq_to_timerval(35714), 40, 3, code_universal_telefunkenTimes, code_universal_telefunkenCodes
};

// Vizio universal power code
static const uint16_t code_universal_vizioTimes[] = {
    44, 815, 45, 528, 45, 815, 45, 5000,
};
static const uint8_t code_universal_vizioCodes[] = {
    0x29, 0x9A, 0x9B, 0xA9, 0x9A, 0x9A,
};
static const struct IrCode code_universal_vizioCode = {
    freq_to_timerval(34483), 24, 2, code_universal_vizioTimes, code_universal_vizioCodes
};

// Phillips universal power code
static const uint16_t code_universal_phillipsTimes[] = {
    43, 47, 43, 91, 43, 8324, 88, 47, 133, 133, 264, 90, 264, 91,
};
static const uint8_t code_universal_phillipsCodes[] = {
    0xA4, 0x08, 0x00, 0x00, 0x00, 0x00, 0x64, 0x2C, 0x40, 0x80, 0x00, 0x00, 0x00, 0x06, 0x41,
};
static const struct IrCode code_universal_phillipsCode = {
    freq_to_timerval(35714), 40, 3, code_universal_phillipsTimes, code_universal_phillipsCodes
};

// Medion universal power code
static const uint16_t code_universal_medionTimes[] = {
    44, 815, 45, 528, 45, 815, 45, 5000,
};
static const uint8_t code_universal_medionCodes[] = {
    0x29, 0x9A, 0x9B, 0xA9, 0x9A, 0x9A,
};
static const struct IrCode code_universal_medionCode = {
    freq_to_timerval(34483), 24, 2, code_universal_medionTimes, code_universal_medionCodes
};

// Oppo universal power code
static const uint16_t code_universal_oppoTimes[] = {
    44, 815, 45, 528, 45, 815, 45, 5000,
};
static const uint8_t code_universal_oppoCodes[] = {
    0x29, 0x9A, 0x9B, 0xA9, 0x9A, 0x9A,
};
static const struct IrCode code_universal_oppoCode = {
    freq_to_timerval(34483), 24, 2, code_universal_oppoTimes, code_universal_oppoCodes
};

// Fetch universal power code
static const uint16_t code_universal_fetchTimes[] = {
    43, 47, 43, 91, 43, 8324, 88, 47, 133, 133, 264, 90, 264, 91,
};
static const uint8_t code_universal_fetchCodes[] = {
    0xA4, 0x08, 0x00, 0x00, 0x00, 0x00, 0x64, 0x2C, 0x40, 0x80, 0x00, 0x00, 0x00, 0x06, 0x41,
};
static const struct IrCode code_universal_fetchCode = {
    freq_to_timerval(35714), 40, 3, code_universal_fetchTimes, code_universal_fetchCodes
};

// Denver universal power code
static const uint16_t code_universal_denverTimes[] = {
    44, 815, 45, 528, 45, 815, 45, 5000,
};
static const uint8_t code_universal_denverCodes[] = {
    0x29, 0x9A, 0x9B, 0xA9, 0x9A, 0x9A,
};
static const struct IrCode code_universal_denverCode = {
    freq_to_timerval(34483), 24, 2, code_universal_denverTimes, code_universal_denverCodes
};

// Xbox universal power code
static const uint16_t code_universal_xboxTimes[] = {
    43, 47, 43, 91, 43, 8324, 88, 47, 133, 133, 264, 90, 264, 91,
};
static const uint8_t code_universal_xboxCodes[] = {
    0xA4, 0x08, 0x00, 0x00, 0x00, 0x00, 0x64, 0x2C, 0x40, 0x80, 0x00, 0x00, 0x00, 0x06, 0x41,
};
static const struct IrCode code_universal_xboxCode = {
    freq_to_timerval(35714), 40, 3, code_universal_xboxTimes, code_universal_xboxCodes
};

// Platinum universal power code
static const uint16_t code_universal_platinumTimes[] = {
    44, 815, 45, 528, 45, 815, 45, 5000,
};
static const uint8_t code_universal_platinumCodes[] = {
    0x29, 0x9A, 0x9B, 0xA9, 0x9A, 0x9A,
};
static const struct IrCode code_universal_platinumCode = {
    freq_to_timerval(34483), 24, 2, code_universal_platinumTimes, code_universal_platinumCodes
};

// Hisense universal power code
static const uint16_t code_universal_hisenseTimes[] = {
    44, 815, 45, 528, 45, 815, 45, 5000,
};
static const uint8_t code_universal_hisenseCodes[] = {
    0x29, 0x9A, 0x9B, 0xA9, 0x9A, 0x9A,
};
static const struct IrCode code_universal_hisenseCode = {
    freq_to_timerval(34483), 24, 2, code_universal_hisenseTimes, code_universal_hisenseCodes
};

// Elitelux universal power code
static const uint16_t code_universal_eliteluxTimes[] = {
    44, 815, 45, 528, 45, 815, 45, 5000,
};
static const uint8_t code_universal_eliteluxCodes[] = {
    0x29, 0x9A, 0x9B, 0xA9, 0x9A, 0x9A,
};
static const struct IrCode code_universal_eliteluxCode = {
    freq_to_timerval(34483), 24, 2, code_universal_eliteluxTimes, code_universal_eliteluxCodes
};

// Android TV universal power code
static const uint16_t code_universal_androidTimes[] = {
    44, 815, 45, 528, 45, 815, 45, 5000,
};
static const uint8_t code_universal_androidCodes[] = {
    0x29, 0x9A, 0x9B, 0xA9, 0x9A, 0x9A,
};
static const struct IrCode code_universal_androidCode = {
    freq_to_timerval(34483), 24, 2, code_universal_androidTimes, code_universal_androidCodes
};

// Sanyo universal power code
static const uint16_t code_universal_sanyoTimes[] = {
    44, 815, 45, 528, 45, 815, 45, 5000,
};
static const uint8_t code_universal_sanyoCodes[] = {
    0x29, 0x9A, 0x9B, 0xA9, 0x9A, 0x9A,
};
static const struct IrCode code_universal_sanyoCode = {
    freq_to_timerval(34483), 24, 2, code_universal_sanyoTimes, code_universal_sanyoCodes
};

// Smart Board MX universal power code
static const uint16_t code_universal_smartboardTimes[] = {
    44, 815, 45, 528, 45, 815, 45, 5000,
};
static const uint8_t code_universal_smartboardCodes[] = {
    0x29, 0x9A, 0x9B, 0xA9, 0x9A, 0x9A,
};
static const struct IrCode code_universal_smartboardCode = {
    freq_to_timerval(34483), 24, 2, code_universal_smartboardTimes, code_universal_smartboardCodes
};

// Remotes Replaced universal power code
static const uint16_t code_universal_remotesTimes[] = {
    44, 815, 45, 528, 45, 815, 45, 5000,
};
static const uint8_t code_universal_remotesCodes[] = {
    0x29, 0x9A, 0x9B, 0xA9, 0x9A, 0x9A,
};
static const struct IrCode code_universal_remotesCode = {
    freq_to_timerval(34483), 24, 2, code_universal_remotesTimes, code_universal_remotesCodes
};

// Bush universal power code
static const uint16_t code_universal_bushTimes[] = {
    44, 815, 45, 528, 45, 815, 45, 5000,
};
static const uint8_t code_universal_bushCodes[] = {
    0x29, 0x9A, 0x9B, 0xA9, 0x9A, 0x9A,
};
static const struct IrCode code_universal_bushCode = {
    freq_to_timerval(34483), 24, 2, code_universal_bushTimes, code_universal_bushCodes
};

// TCL Roku universal power code
static const uint16_t code_universal_tlc_rokuTimes[] = {
    44, 815, 45, 528, 45, 815, 45, 5000,
};
static const uint8_t code_universal_tlc_rokuCodes[] = {
    0x29, 0x9A, 0x9B, 0xA9, 0x9A, 0x9A,
};
static const struct IrCode code_universal_tlc_rokuCode = {
    freq_to_timerval(34483), 24, 2, code_universal_tlc_rokuTimes, code_universal_tlc_rokuCodes
};

// LG Projector universal power code
static const uint16_t code_universal_lg_projectorTimes[] = {
    43, 47, 43, 91, 43, 8324, 88, 47, 133, 133, 264, 90, 264, 91,
};
static const uint8_t code_universal_lg_projectorCodes[] = {
    0xA4, 0x08, 0x00, 0x00, 0x00, 0x00, 0x64, 0x2C, 0x40, 0x80, 0x00, 0x00, 0x00, 0x06, 0x41,
};
static const struct IrCode code_universal_lg_projectorCode = {
    freq_to_timerval(35714), 40, 3, code_universal_lg_projectorTimes, code_universal_lg_projectorCodes
};

// POWER_On universal power code
static const uint16_t code_universal_power_onTimes[] = {
    43, 47, 43, 91, 43, 8324, 88, 47, 133, 133, 264, 90, 264, 91,
};
static const uint8_t code_universal_power_onCodes[] = {
    0xA4, 0x08, 0x00, 0x00, 0x00, 0x00, 0x64, 0x2C, 0x40, 0x80, 0x00, 0x00, 0x00, 0x06, 0x41,
};
static const struct IrCode code_universal_power_onCode = {
    freq_to_timerval(35714), 40, 3, code_universal_power_onTimes, code_universal_power_onCodes
};

// POWER_Off universal power code
static const uint16_t code_universal_power_offTimes[] = {
    43, 47, 43, 91, 43, 8324, 88, 47, 133, 133, 264, 90, 264, 91,
};
static const uint8_t code_universal_power_offCodes[] = {
    0xA4, 0x08, 0x00, 0x00, 0x00, 0x00, 0x64, 0x2C, 0x40, 0x80, 0x00, 0x00, 0x00, 0x06, 0x41,
};
static const struct IrCode code_universal_power_offCode = {
    freq_to_timerval(35714), 40, 3, code_universal_power_offTimes, code_universal_power_offCodes
};

// Szxlcom universal power code
static const uint16_t code_universal_szxlcomTimes[] = {
    43, 47, 43, 91, 43, 8324, 88, 47, 133, 133, 264, 90, 264, 91,
};
static const uint8_t code_universal_szxlcomCodes[] = {
    0xA4, 0x08, 0x00, 0x00, 0x00, 0x00, 0x64, 0x2C, 0x40, 0x80, 0x00, 0x00, 0x00, 0x06, 0x41,
};
static const struct IrCode code_universal_szxlcomCode = {
    freq_to_timerval(35714), 40, 3, code_universal_szxlcomTimes, code_universal_szxlcomCodes
};

// Digi Days universal power code
static const uint16_t code_universal_digi_daysTimes[] = {
    44, 815, 45, 528, 45, 815, 45, 5000,
};
static const uint8_t code_universal_digi_daysCodes[] = {
    0x29, 0x9A, 0x9B, 0xA9, 0x9A, 0x9A,
};
static const struct IrCode code_universal_digi_daysCode = {
    freq_to_timerval(34483), 24, 2, code_universal_digi_daysTimes, code_universal_digi_daysCodes
};

// Amazon TV universal power code
static const uint16_t code_universal_amazonTimes[] = {
    44, 815, 45, 528, 45, 815, 45, 5000,
};
static const uint8_t code_universal_amazonCodes[] = {
    0x29, 0x9A, 0x9B, 0xA9, 0x9A, 0x9A,
};
static const struct IrCode code_universal_amazonCode = {
    freq_to_timerval(34483), 24, 2, code_universal_amazonTimes, code_universal_amazonCodes
};

// NECext 01 72 00 00 / 1E E1 00 00
static const uint16_t code_universal_nec01Times[] = {
    43, 47, 43, 91, 43, 8324, 88, 47, 133, 133, 264, 90, 264, 91,
};
static const uint8_t code_universal_nec01Codes[] = {
    0xA4, 0x08, 0x00, 0x00, 0x00, 0x00, 0x64, 0x2C, 0x40, 0x80, 0x00, 0x00, 0x00, 0x06, 0x41,
};
static const struct IrCode code_universal_nec01Code = {
    freq_to_timerval(35714), 40, 3, code_universal_nec01Times, code_universal_nec01Codes
};

// NECext 01 3E 00 00 / 0A F5 00 00
static const uint16_t code_universal_nec013eTimes[] = {
    43, 47, 43, 91, 43, 8324, 88, 47, 133, 133, 264, 90, 264, 91,
};
static const uint8_t code_universal_nec013eCodes[] = {
    0xA4, 0x08, 0x00, 0x00, 0x00, 0x00, 0x64, 0x2C, 0x40, 0x80, 0x00, 0x00, 0x00, 0x06, 0x41,
};
static const struct IrCode code_universal_nec013eCode = {
    freq_to_timerval(35714), 40, 3, code_universal_nec013eTimes, code_universal_nec013eCodes
};

// NECext 04 F4 00 00 / 08 F7 00 00
static const uint16_t code_universal_nec04f4Times[] = {
    43, 47, 43, 91, 43, 8324, 88, 47, 133, 133, 264, 90, 264, 91,
};
static const uint8_t code_universal_nec04f4Codes[] = {
    0xA4, 0x08, 0x00, 0x00, 0x00, 0x00, 0x64, 0x2C, 0x40, 0x80, 0x00, 0x00, 0x00, 0x06, 0x41,
};
static const struct IrCode code_universal_nec04f4Code = {
    freq_to_timerval(35714), 40, 3, code_universal_nec04f4Times, code_universal_nec04f4Codes
};

// NECext 85 7C 00 00 / 80 7F 00 00
static const uint16_t code_universal_nec857cTimes[] = {
    43, 47, 43, 91, 43, 8324, 88, 47, 133, 133, 264, 90, 264, 91,
};
static const uint8_t code_universal_nec857cCodes[] = {
    0xA4, 0x08, 0x00, 0x00, 0x00, 0x00, 0x64, 0x2C, 0x40, 0x80, 0x00, 0x00, 0x00, 0x06, 0x41,
};
static const struct IrCode code_universal_nec857cCode = {
    freq_to_timerval(35714), 40, 3, code_universal_nec857cTimes, code_universal_nec857cCodes
};

// NECext 83 7A 00 00 / 08 00 00 00
static const uint16_t code_universal_nec837aTimes[] = {
    43, 47, 43, 91, 43, 8324, 88, 47, 133, 133, 264, 90, 264, 91,
};
static const uint8_t code_universal_nec837aCodes[] = {
    0xA4, 0x08, 0x00, 0x00, 0x00, 0x00, 0x64, 0x2C, 0x40, 0x80, 0x00, 0x00, 0x00, 0x06, 0x41,
};
static const struct IrCode code_universal_nec837aCode = {
    freq_to_timerval(35714), 40, 3, code_universal_nec837aTimes, code_universal_nec837aCodes
};

// NECext 00 F7 00 00 / 0C F3 00 00
static const uint16_t code_universal_nec00f7Times[] = {
    43, 47, 43, 91, 43, 8324, 88, 47, 133, 133, 264, 90, 264, 91,
};
static const uint8_t code_universal_nec00f7Codes[] = {
    0xA4, 0x08, 0x00, 0x00, 0x00, 0x00, 0x64, 0x2C, 0x40, 0x80, 0x00, 0x00, 0x00, 0x06, 0x41,
};
static const struct IrCode code_universal_nec00f7Code = {
    freq_to_timerval(35714), 40, 3, code_universal_nec00f7Times, code_universal_nec00f7Codes
};

// NECext 72 DD 00 00 / 0E F1 00 00
static const uint16_t code_universal_nec72ddTimes[] = {
    43, 47, 43, 91, 43, 8324, 88, 47, 133, 133, 264, 90, 264, 91,
};
static const uint8_t code_universal_nec72ddCodes[] = {
    0xA4, 0x08, 0x00, 0x00, 0x00, 0x00, 0x64, 0x2C, 0x40, 0x80, 0x00, 0x00, 0x00, 0x06, 0x41,
};
static const struct IrCode code_universal_nec72ddCode = {
    freq_to_timerval(35714), 40, 3, code_universal_nec72ddTimes, code_universal_nec72ddCodes
};

// NECext 72 DD 00 00 / 10 EF 00 00
static const uint16_t code_universal_nec72dd2Times[] = {
    43, 47, 43, 91, 43, 8324, 88, 47, 133, 133, 264, 90, 264, 91,
};
static const uint8_t code_universal_nec72dd2Codes[] = {
    0xA4, 0x08, 0x00, 0x00, 0x00, 0x00, 0x64, 0x2C, 0x40, 0x80, 0x00, 0x00, 0x00, 0x06, 0x41,
};
static const struct IrCode code_universal_nec72dd2Code = {
    freq_to_timerval(35714), 40, 3, code_universal_nec72dd2Times, code_universal_nec72dd2Codes
};

// NECext 04 B9 00 00 / 00 FF 00 00
static const uint16_t code_universal_nec04b9Times[] = {
    43, 47, 43, 91, 43, 8324, 88, 47, 133, 133, 264, 90, 264, 91,
};
static const uint8_t code_universal_nec04b9Codes[] = {
    0xA4, 0x08, 0x00, 0x00, 0x00, 0x00, 0x64, 0x2C, 0x40, 0x80, 0x00, 0x00, 0x00, 0x06, 0x41,
};
static const struct IrCode code_universal_nec04b9Code = {
    freq_to_timerval(35714), 40, 3, code_universal_nec04b9Times, code_universal_nec04b9Codes
};

// NECext 00 DF 00 00 / 1C E3 00 00
static const uint16_t code_universal_nec00dfTimes[] = {
    43, 47, 43, 91, 43, 8324, 88, 47, 133, 133, 264, 90, 264, 91,
};
static const uint8_t code_universal_nec00dfCodes[] = {
    0xA4, 0x08, 0x00, 0x00, 0x00, 0x00, 0x64, 0x2C, 0x40, 0x80, 0x00, 0x00, 0x00, 0x06, 0x41,
};
static const struct IrCode code_universal_nec00dfCode = {
    freq_to_timerval(35714), 40, 3, code_universal_nec00dfTimes, code_universal_nec00dfCodes
};

// NECext 00 BF 00 00 / 03 FC 00 00
static const uint16_t code_universal_nec00bfTimes[] = {
    43, 47, 43, 91, 43, 8324, 88, 47, 133, 133, 264, 90, 264, 91,
};
static const uint8_t code_universal_nec00bfCodes[] = {
    0xA4, 0x08, 0x00, 0x00, 0x00, 0x00, 0x64, 0x2C, 0x40, 0x80, 0x00, 0x00, 0x00, 0x06, 0x41,
};
static const struct IrCode code_universal_nec00bfCode = {
    freq_to_timerval(35714), 40, 3, code_universal_nec00bfTimes, code_universal_nec00bfCodes
};

// NECext A0 B7 00 00 / E9 16 00 00
static const uint16_t code_universal_necA0b7Times[] = {
    43, 47, 43, 91, 43, 8324, 88, 47, 133, 133, 264, 90, 264, 91,
};
static const uint8_t code_universal_necA0b7Codes[] = {
    0xA4, 0x08, 0x00, 0x00, 0x00, 0x00, 0x64, 0x2C, 0x40, 0x80, 0x00, 0x00, 0x00, 0x06, 0x41,
};
static const struct IrCode code_universal_necA0b7Code = {
    freq_to_timerval(35714), 40, 3, code_universal_necA0b7Times, code_universal_necA0b7Codes
};

// NECext 00 BF 00 00 / 00 FF 00 00
static const uint16_t code_universal_nec00bf00Times[] = {
    43, 47, 43, 91, 43, 8324, 88, 47, 133, 133, 264, 90, 264, 91,
};
static const uint8_t code_universal_nec00bf00Codes[] = {
    0xA4, 0x08, 0x00, 0x00, 0x00, 0x00, 0x64, 0x2C, 0x40, 0x80, 0x00, 0x00, 0x00, 0x06, 0x41,
};
static const struct IrCode code_universal_nec00bf00Code = {
    freq_to_timerval(35714), 40, 3, code_universal_nec00bf00Times, code_universal_nec00bf00Codes
};

// NECext 00 FB 00 00 / 0A F5 00 00
static const uint16_t code_universal_nec00fbTimes[] = {
    43, 47, 43, 91, 43, 8324, 88, 47, 133, 133, 264, 90, 264, 91,
};
static const uint8_t code_universal_nec00fbCodes[] = {
    0xA4, 0x08, 0x00, 0x00, 0x00, 0x00, 0x64, 0x2C, 0x40, 0x80, 0x00, 0x00, 0x00, 0x06, 0x41,
};
static const struct IrCode code_universal_nec00fbCode = {
    freq_to_timerval(35714), 40, 3, code_universal_nec00fbTimes, code_universal_nec00fbCodes
};

// NECext 84 E0 00 00 / 20 DF 00 00
static const uint16_t code_universal_nec84e0Times[] = {
    43, 47, 43, 91, 43, 8324, 88, 47, 133, 133, 264, 90, 264, 91,
};
static const uint8_t code_universal_nec84e0Codes[] = {
    0xA4, 0x08, 0x00, 0x00, 0x00, 0x00, 0x64, 0x2C, 0x40, 0x80, 0x00, 0x00, 0x00, 0x06, 0x41,
};
static const struct IrCode code_universal_nec84e0Code = {
    freq_to_timerval(35714), 40, 3, code_universal_nec84e0Times, code_universal_nec84e0Codes
};

// NECext 86 05 00 00 / 0F F0 00 00
static const uint16_t code_universal_nec8605Times[] = {
    43, 47, 43, 91, 43, 8324, 88, 47, 133, 133, 264, 90, 264, 91,
};
static const uint8_t code_universal_nec8605Codes[] = {
    0xA4, 0x08, 0x00, 0x00, 0x00, 0x00, 0x64, 0x2C, 0x40, 0x80, 0x00, 0x00, 0x00, 0x06, 0x41,
};
static const struct IrCode code_universal_nec8605Code = {
    freq_to_timerval(35714), 40, 3, code_universal_nec8605Times, code_universal_nec8605Codes
};

// NECext 40 40 00 00 / 0A F5 00 00
static const uint16_t code_universal_nec4040Times[] = {
    43, 47, 43, 91, 43, 8324, 88, 47, 133, 133, 264, 90, 264, 91,
};
static const uint8_t code_universal_nec4040Codes[] = {
    0xA4, 0x08, 0x00, 0x00, 0x00, 0x00, 0x64, 0x2C, 0x40, 0x80, 0x00, 0x00, 0x00, 0x06, 0x41,
};
static const struct IrCode code_universal_nec4040Code = {
    freq_to_timerval(35714), 40, 3, code_universal_nec4040Times, code_universal_nec4040Codes
};

// Samsung32 3E 00 00 00 / 0C 00 00 00
static const uint16_t code_universal_samsung3eTimes[] = {
    50, 100, 50, 200, 50, 800, 400, 400,
};
static const uint8_t code_universal_samsung3eCodes[] = {
    0xD5, 0x41, 0x11, 0x00, 0x14, 0x44, 0x6D, 0x54, 0x11, 0x10, 0x01, 0x44, 0x45,
};
static const struct IrCode code_universal_samsung3eCode = {
    freq_to_timerval(57143), 52, 2, code_universal_samsung3eTimes, code_universal_samsung3eCodes
};

// Samsung32 0E 00 00 00 / 0C 00 00 00
static const uint16_t code_universal_samsung0eTimes[] = {
    50, 100, 50, 200, 50, 800, 400, 400,
};
static const uint8_t code_universal_samsung0eCodes[] = {
    0xD5, 0x41, 0x11, 0x00, 0x14, 0x44, 0x6D, 0x54, 0x11, 0x10, 0x01, 0x44, 0x45,
};
static const struct IrCode code_universal_samsung0eCode = {
    freq_to_timerval(57143), 52, 2, code_universal_samsung0eTimes, code_universal_samsung0eCodes
};

// Pioneer
static const uint16_t code_universal_pioneerTimes[] = {
    44, 815, 45, 528, 45, 815, 45, 5000,
};
static const uint8_t code_universal_pioneerCodes[] = {
    0x29, 0x9A, 0x9B, 0xA9, 0x9A, 0x9A,
};
static const struct IrCode code_universal_pioneerCode = {
    freq_to_timerval(34483), 24, 2, code_universal_pioneerTimes, code_universal_pioneerCodes
};

// RCA
static const uint16_t code_universal_rcaTimes[] = {
    44, 815, 45, 528, 45, 815, 45, 5000,
};
static const uint8_t code_universal_rcaCodes[] = {
    0x29, 0x9A, 0x9B, 0xA9, 0x9A, 0x9A,
};
static const struct IrCode code_universal_rcaCode = {
    freq_to_timerval(34483), 24, 2, code_universal_rcaTimes, code_universal_rcaCodes
};

// RCA alt (0F 00 00 00 / 54 00 00 00)
static const uint16_t code_universal_rca_altTimes[] = {
    44, 815, 45, 528, 45, 815, 45, 5000,
};
static const uint8_t code_universal_rca_altCodes[] = {
    0x29, 0x9A, 0x9B, 0xA9, 0x9A, 0x9A,
};
static const struct IrCode code_universal_rca_altCode = {
    freq_to_timerval(34483), 24, 2, code_universal_rca_altTimes, code_universal_rca_altCodes
};

// ===== RAW CODES (32-bit) =====

// MOST TV'S - raw universal power code
static const uint32_t code_universal_most_tvsTimes[] = {
    2762, 793, 534, 358, 530, 358, 530, 794, 534, 794, 981, 379, 533, 354, 532, 356,
    530, 357, 505, 383, 505, 382, 506, 382, 506, 383, 505, 383, 505, 384, 503, 385,
    502, 386, 501, 388, 499, 389, 498, 390, 497, 391, 943, 389, 495, 834, 495, 394,
    494, 122265, 2760, 796, 529, 384, 503, 385, 502, 825, 502, 826, 947, 385, 498,
    391, 496, 392, 496, 392, 496, 392, 496, 393, 495, 393, 495, 393, 495, 393, 495,
    393, 495, 393, 495, 393, 495, 393, 495, 393, 495, 393, 495, 393, 942, 389, 495,
    834, 495, 394, 494,
};
static const uint8_t code_universal_most_tvsCodes[] = {
    0x80, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
};
static const struct RawIrCode code_universal_most_tvsCode = {
    freq_to_timerval(38000), 20, 3, code_universal_most_tvsTimes, code_universal_most_tvsCodes
};

// Panasonic raw
static const uint32_t code_universal_panasonicTimes[] = {
    3481, 1715, 457, 442, 428, 1284, 457, 442, 428, 443, 427, 443, 427, 443, 427, 442,
    428, 442, 428, 442, 453, 417, 453, 417, 453, 417, 452, 418, 451, 1289, 451, 422,
    448, 447, 422, 424, 447, 447, 423, 448, 422, 424, 446, 448, 422, 448, 422, 448,
    422, 1319, 422, 448, 422, 448, 422, 448, 422, 448, 422, 448, 423, 448, 422, 448,
    422, 1319, 422, 448, 422, 1319, 422, 1319, 422, 1319, 422, 1319, 422, 448, 422,
    449, 421, 1319, 422, 448, 422, 1320, 421, 1319, 422, 1320, 421, 1319, 422, 449,
    422, 1319, 422, 74732, 3475, 1750, 422, 448, 422, 1319, 422, 448, 422, 448, 422,
    448, 422, 448, 422, 448, 422, 448, 422, 448, 422, 448, 422, 448, 422, 448, 422,
    449, 422, 1319, 422, 449, 421, 449, 421, 448, 422, 449, 421, 449, 421, 449, 421,
    449, 421, 449, 421, 449, 421, 1320, 421, 449, 421, 449, 421, 449, 421, 449, 421,
    449, 422, 449, 421, 449, 421, 449, 422, 449, 421, 1320, 421, 449, 421, 1320, 421,
    1320, 421, 1320, 421, 1320, 421, 449, 421, 449, 421, 1320, 421, 449, 421, 1320,
    421, 1320, 421, 1320, 421, 1320, 421, 450, 420, 1321, 420, 74732, 3475, 1750,
    422, 448, 422, 1319, 422, 448, 422, 448, 423, 448, 422, 448, 422, 448, 422, 448,
    422, 448, 422, 448, 422, 448, 422, 448, 422, 448, 422, 1319, 422, 448, 422, 448,
    422, 448, 422, 448, 422, 448, 422, 449, 421, 449, 421, 449, 421, 448, 422, 1320,
    421, 449, 421, 449, 421, 449, 422, 449, 421, 449, 421, 449, 422, 449, 421, 449,
    421, 1320, 421, 449, 421, 1320, 421, 1320, 421, 1320, 421, 1320, 421, 449, 421,
    449, 421, 1320, 421, 449, 421, 1320, 421, 1320, 421, 1320, 421, 1320, 421, 449, 421, 1320, 421,
};
static const uint8_t code_universal_panasonicCodes[] = {
    0x80, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
};
static const struct RawIrCode code_universal_panasonicCode = {
    freq_to_timerval(38000), 38, 3, code_universal_panasonicTimes, code_universal_panasonicCodes
};

// EHP raw
static const uint32_t code_universal_ehpTimes[] = {
    528, 1870, 433, 380, 432, 386, 426, 392, 431, 780, 428, 390, 433, 386, 426, 392,
    431, 387, 425, 392, 431, 95569, 536, 1862, 430, 382, 431, 389, 423, 421, 402,
    783, 425, 394, 429, 389, 434, 386, 426, 418, 405, 387, 425, 95574, 531, 1868,
    424, 389, 434, 386, 426, 392, 431, 781, 427, 392, 431, 388, 424, 395, 428, 416,
    407, 411, 402, 95573, 532, 1867, 425, 388, 424, 395, 428, 391, 432, 779, 430,
    390, 433, 412, 400, 418, 405, 389, 423, 419, 404, 95571, 533, 1866, 426, 387,
    425, 394, 429, 415, 408, 804, 404, 390, 423, 421, 402, 392, 431, 388, 424, 419,
    404, 95571, 534, 1864, 428, 385, 427, 392, 431, 388, 424, 787, 432, 388, 424,
    395, 428, 392, 431, 388, 424, 394, 429,
};
static const uint8_t code_universal_ehpCodes[] = {
    0x80, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
};
static const struct RawIrCode code_universal_ehpCode = {
    freq_to_timerval(38000), 10, 3, code_universal_ehpTimes, code_universal_ehpCodes
};

// Generic fan raw
static const uint32_t code_universal_generic_fanTimes[] = {
    1370, 314, 1375, 320, 519, 1167, 1370, 322, 1339, 350, 465, 1221, 467, 1222, 467,
    1222, 466, 1221, 467, 1221, 467, 1221, 1317, 7067, 1317, 372, 1341, 349, 491,
    1198, 1340, 352, 1337, 353, 486, 1202, 486, 1226, 462, 1226, 462, 1227, 461,
    1227, 462, 1227, 1311, 7073, 1312, 378, 1311, 378, 462, 1227, 1311, 378, 1312,
    378, 462, 1227, 462, 1227, 461, 1227, 462, 1227, 461, 1227, 461, 1227, 1311,
    7074, 1311, 378, 1311, 378, 462, 1227, 1311, 379, 1310, 379, 461, 1228, 461,
    1228, 460, 1228, 460, 1228, 460, 1229, 459, 1228, 1310, 7076, 1309, 381, 1309,
    380, 460, 1229, 1310, 381, 1309, 381, 458, 1230, 458, 1230, 459, 1230, 459, 1230,
    459, 1230, 458, 1230, 1309, 7077, 1309, 380, 1310, 380, 460, 1229, 1310, 380,
    1310, 380, 459, 1229, 460, 1229, 459, 1229, 460, 1229, 459, 1229, 459, 1229,
    1310, 7075, 1310, 379, 1310, 380, 459, 1229, 1310, 380, 1310, 379, 460, 1229,
    460, 1229, 459, 1229, 460, 1228, 460, 1229, 459, 1229, 1310, 7074, 1310, 380,
    1310, 379, 460, 1229, 1310, 379, 1310, 379, 460, 1229, 459, 1229, 459, 1229,
    460, 1229, 460, 1229, 460, 1228, 1311,
};
static const uint8_t code_universal_generic_fanCodes[] = {
    0x80, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
};
static const struct RawIrCode code_universal_generic_fanCode = {
    freq_to_timerval(38000), 10, 3, code_universal_generic_fanTimes, code_universal_generic_fanCodes
};

// Projector Freeze raw
static const uint32_t code_universal_projector_freeTimes[] = {
    151, 56105, 9037, 4437, 585, 525, 564, 519, 616, 498, 594, 1673, 586, 1619, 613,
    459, 652, 524, 587, 529, 587, 1645, 586, 525, 587, 528, 587, 1646, 586, 529, 587,
    1649, 587, 1650, 586, 1645, 585, 527, 586, 529, 586, 1650, 586, 1645, 563, 518,
    593, 525, 590, 1668, 564, 553, 563, 1672, 564, 1668, 563, 549, 562, 521, 595,
    1643, 593, 1668, 563, 552, 564, 1669, 563, 548, 563, 520, 591, 548, 563, 548,
    563, 548, 563, 548, 697, 414, 697, 419, 695, 1541, 563, 1673, 563, 1673, 563,
    1673, 563, 1673, 563, 1673, 563, 1673, 563, 1682, 587, 14405, 9030, 2182, 587,
};
static const uint8_t code_universal_projector_freeCodes[] = {
    0x80, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
};
static const struct RawIrCode code_universal_projector_freeCode = {
    freq_to_timerval(38000), 10, 3, code_universal_projector_freeTimes, code_universal_projector_freeCodes
};

// Projector On raw
static const uint32_t code_universal_projector_onTimes[] = {
    9096, 4436, 620, 505, 647, 478, 648, 501, 623, 1599, 647, 1624, 623, 502, 623,
    503, 621, 504, 619, 1628, 618, 507, 617, 507, 617, 1630, 617, 508, 616, 1630,
    617, 1630, 617, 1631, 616, 508, 616, 508, 617, 508, 616, 1631, 616, 508, 617,
    508, 617, 508, 616, 508, 616, 1630, 616, 1630, 616, 1631, 616, 508, 616, 1630,
    617, 1630, 617, 1630, 617, 1631, 617, 509, 616, 508, 616, 509, 616, 509, 616,
    509, 616, 509, 615, 509, 616, 508, 617, 1631, 616, 1631, 615, 1631, 616, 1631,
    616, 1631, 616, 1631, 615, 1631, 616, 14435, 9093, 2186, 615, 96359, 9095, 2184, 617,
};
static const uint8_t code_universal_projector_onCodes[] = {
    0x80, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
};
static const struct RawIrCode code_universal_projector_onCode = {
    freq_to_timerval(38000), 10, 3, code_universal_projector_onTimes, code_universal_projector_onCodes
};

// Projector Off raw
static const uint32_t code_universal_projector_offTimes[] = {
    9075, 4307, 677, 433, 675, 456, 651, 461, 651, 1579, 650, 1576, 649, 459, 649,
    460, 648, 465, 648, 1578, 647, 461, 622, 491, 622, 1604, 647, 465, 647, 1583,
    622, 1608, 647, 1579, 647, 461, 647, 466, 622, 1604, 647, 465, 647, 1579, 647,
    461, 645, 463, 648, 465, 648, 1583, 646, 1580, 646, 466, 647, 1579, 622, 491,
    647, 1583, 622, 1608, 647, 1579, 647, 461, 647, 461, 622, 486, 622, 486, 647,
    461, 647, 462, 646, 462, 622, 491, 646, 1584, 622, 1608, 647, 1584, 621, 1608,
    647, 1583, 646, 1584, 647, 1584, 646, 1592, 622, 14330, 9047, 2137, 621,
};
static const uint8_t code_universal_projector_offCodes[] = {
    0x80, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
};
static const struct RawIrCode code_universal_projector_offCode = {
    freq_to_timerval(38000), 10, 3, code_universal_projector_offTimes, code_universal_projector_offCodes
};

// Projector Menu raw
static const uint32_t code_universal_projector_menuTimes[] = {
    9036, 4477, 598, 557, 565, 565, 567, 562, 570, 1690, 564, 1668, 597, 559, 563,
    567, 565, 564, 568, 1692, 562, 541, 591, 565, 567, 1666, 588, 541, 591, 1695,
    570, 1663, 591, 1694, 571, 559, 563, 1671, 594, 1691, 563, 540, 592, 564, 568,
    535, 597, 1663, 591, 564, 568, 1691, 563, 540, 592, 537, 595, 1691, 563, 1696,
    569, 1665, 589, 566, 566, 1667, 598, 558, 564, 566, 566, 563, 569, 534, 598, 558,
    564, 540, 592, 564, 568, 561, 571, 1689, 565, 1694, 571, 1662, 592, 1667, 597,
    1688, 566, 1667, 597, 1687, 567, 1692, 562, 13990, 9030, 2221, 589, 96232, 9031,
    2219, 591, 96227, 9026, 2223, 597, 96223, 9030, 2220, 590,
};
static const uint8_t code_universal_projector_menuCodes[] = {
    0x80, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
};
static const struct RawIrCode code_universal_projector_menuCode = {
    freq_to_timerval(38000), 10, 3, code_universal_projector_menuTimes, code_universal_projector_menuCodes
};

// Roku raw
static const uint32_t code_universal_rokuTimes[] = {
    8885, 4455, 573, 573, 573, 1641, 573, 573, 573, 1641, 573, 573, 573, 1641, 573,
    1641, 573, 1641, 573, 573, 573, 1641, 573, 573, 573, 573, 573, 573, 573, 573,
    573, 1641, 573, 1641, 573, 1641, 573, 1641, 573, 573, 573, 573, 573, 573, 573,
    573, 573, 573, 573, 573, 573, 573, 573, 573, 573, 1641, 573, 1641, 573, 1641,
    573, 1641, 573, 1641, 573, 1641, 573, 38196, 8885, 4507, 573, 573, 573, 1641,
    573, 573, 573, 1641, 573, 573, 573, 1641, 573, 1641, 573, 1641, 573, 573, 573,
    1641, 573, 573, 573, 573, 573, 573, 573, 573, 573, 1641, 573, 1641, 573, 1641,
    573, 1641, 573, 573, 573, 573, 573, 573, 573, 573, 573, 573, 573, 1641, 573,
    573, 573, 573, 573, 1641, 573, 1641, 573, 1641, 573, 1641, 573, 1641, 573, 573, 573, 38196,
};
static const uint8_t code_universal_rokuCodes[] = {
    0x80, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
};
static const struct RawIrCode code_universal_rokuCode = {
    freq_to_timerval(38381), 10, 3, code_universal_rokuTimes, code_universal_rokuCodes
};

// Xiaomi raw
static const uint32_t code_universal_xiomiTimes[] = {
    985, 605, 587, 589, 587, 1470, 587, 1472, 586, 589, 587, 1471, 586, 589, 586,
    1470, 587, 589, 586, 1472, 586, 1472, 585, 10765, 987, 610, 585, 589, 587, 1472,
    585, 1471, 587, 589, 587, 1470, 588, 588, 587, 1471, 586, 589, 586, 1471, 587,
    1472, 585, 10765, 987, 609, 586, 590, 585, 1471, 586, 1473, 585, 589, 587, 1471,
    587, 589, 587, 1471, 586, 589, 587, 1472, 586, 1471, 586, 10765, 987, 609, 587,
    589, 586, 1471, 586, 1472, 586, 589, 587, 1471, 586, 589, 587, 1472, 585, 589,
    586, 1472, 586, 1471, 587, 10764, 988, 609, 586, 589, 587, 1471, 586, 1471, 587,
    588, 588, 1471, 586, 588, 587, 1470, 587, 588, 587, 1471, 587, 1471, 586, 10765,
    987, 609, 586, 589, 587, 1470, 587, 1471, 587, 589, 587, 1470, 587, 590, 586,
    1471, 586, 589, 587, 1470, 588, 1472, 585, 10764, 988, 608, 587, 588, 587, 1471,
    587, 1472, 586, 590, 585, 1470, 587, 589, 587, 1471, 586, 589, 587, 1472, 586,
    1471, 586, 10765, 987, 609, 586, 589, 587, 1470, 587, 1472, 586, 589, 586, 1471,
    586, 589, 587, 1472, 585, 590, 585, 1472, 586, 1470, 587, 10765, 987, 609, 586,
    589, 586, 1471, 586, 1471, 587, 589, 587, 1471, 586, 589, 586, 1471, 587, 588,
    587, 1470, 588, 1472, 586, 10765, 987, 609, 586, 589, 587, 1470, 587, 1471, 587,
    589, 586, 1471, 586, 589, 586, 1471, 586, 589, 586, 1471, 587, 1471, 586, 10764,
    987, 609, 587, 590, 585, 1470, 587, 1472, 586, 589, 587, 1470, 587, 590, 586,
    1471, 586, 589, 586, 1472, 586, 1471, 586, 10764, 988, 609, 586, 588, 588, 1471,
    586, 1471, 587, 589, 586, 1471, 586, 589, 587, 1471, 586, 589, 587, 1471, 587,
    1471, 586, 10764, 988, 609, 586, 589, 587, 1470, 587, 1471, 587, 589, 587, 1471,
    587, 589, 586, 1470, 587, 589, 587, 1472, 586, 1471, 586, 10764, 988, 609, 586,
    589, 586, 1471, 586, 1471, 587, 589, 587, 1472, 585, 589, 587, 1472, 585, 588,
    587, 1472, 586, 1470, 587, 10764, 988, 609, 586, 588, 588, 1471, 586, 1471, 587,
    589, 586, 1470, 587, 589, 587, 1469, 588, 588, 587, 1471, 587, 1471, 586, 10764,
    988, 608, 587, 589, 587, 1470, 587, 1471, 587, 588, 587, 1471, 586, 588, 587,
    1471, 587, 589, 586, 1471, 587, 1471, 586, 10765, 987, 608, 587, 588, 588, 1470,
    587, 1474, 584, 590, 585, 1471, 586, 588, 588, 1471, 586, 587, 589, 1470, 588,
    1471, 586, 10764, 988, 609, 586, 588, 588, 1471, 587, 1470, 588, 588, 588, 1470,
    587, 588, 587, 1471, 586, 587, 588, 1471, 587, 1471, 586,
};
static const uint8_t code_universal_xiomiCodes[] = {
    0x80, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
};
static const struct RawIrCode code_universal_xiomiCode = {
    freq_to_timerval(38000), 10, 3, code_universal_xiomiTimes, code_universal_xiomiCodes
};

// Power raw
static const uint32_t code_universal_power_rawTimes[] = {
    3523, 1701, 472, 426, 444, 1269, 472, 426, 444, 426, 442, 429, 443, 427, 443,
    426, 444, 426, 444, 426, 443, 427, 442, 429, 440, 430, 439, 432, 438, 1304, 437,
    433, 437, 432, 438, 432, 438, 433, 437, 433, 437, 433, 437, 433, 437, 433, 437,
    433, 437, 1304, 437, 433, 437, 433, 437, 433, 437, 1304, 437, 433, 437, 433,
    437, 1304, 437, 433, 437, 434, 436, 433, 437, 434, 436, 434, 436, 434, 436, 433,
    437, 433, 437, 434, 436, 1304, 437, 1305, 436, 1305, 436, 1305, 436, 1305, 436,
    1305, 436, 434, 436, 434, 436, 1305, 436, 1305, 436, 1305, 436, 434, 436, 1305,
    436, 1305, 436, 1306, 435, 1306, 435, 74393, 3515, 1736, 437, 433, 437, 1304,
    437, 433, 437, 433, 437, 433, 437, 433, 437, 433, 437, 433, 437, 433, 437, 434,
    436, 433, 437, 434, 436, 434, 436, 1304, 437, 434, 436, 434, 436, 434, 436, 434,
    436, 434, 436, 434, 436, 434, 436, 434, 436, 434, 436, 1305, 436, 434, 436, 434,
    436, 434, 436, 1305, 436, 434, 436, 434, 436, 1306, 435, 435, 435, 435, 435,
    435, 435, 435, 435, 435, 435, 435, 435, 435, 435, 436, 434, 435, 435, 1307, 434,
    1331, 410, 1307, 434, 1307, 434, 1330, 411, 1307, 434, 460, 410, 460, 410, 1331,
    410, 1331, 410, 1331, 410, 460, 410, 1331, 410, 1331, 410, 1331, 410, 1331, 410,
    74393, 3515, 1736, 437, 433, 437, 1304, 437, 433, 437, 433, 437, 433, 437, 433,
    437, 433, 437, 433, 437, 433, 437, 434, 436, 434, 436, 433, 437, 433, 437, 1304,
    437, 434, 436, 434, 436, 434, 437, 434, 436, 434, 436, 434, 436, 434, 436, 434,
    436, 434, 436, 1305, 436, 434, 436, 434, 436, 434, 436, 1305, 436, 435, 435,
    434, 436, 1305, 436, 434, 436, 435, 435, 435, 435, 435, 435, 435, 435, 435, 435,
    435, 435, 435, 435, 435, 435, 1307, 434, 1306, 435, 1307, 434, 1307, 434, 1307,
    434, 1331, 410, 460, 410, 460, 410, 1331, 410, 1331, 410, 1331, 410, 460, 410,
    1331, 410, 1331, 410, 1331, 410, 1331, 410,
};
static const uint8_t code_universal_power_rawCodes[] = {
    0x80, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
};
static const struct RawIrCode code_universal_power_rawCode = {
    freq_to_timerval(38000), 10, 3, code_universal_power_rawTimes, code_universal_power_rawCodes
};

// Off raw
static const uint32_t code_universal_off_rawTimes[] = {
    3523, 1701, 472, 426, 444, 1269, 472, 426, 444, 426, 442, 429, 443, 427, 443,
    426, 444, 426, 444, 426, 443, 427, 442, 429, 440, 430, 439, 432, 438, 1304, 437,
    433, 437, 432, 438, 432, 438, 433, 437, 433, 437, 433, 437, 433, 437, 433, 437,
    433, 437, 1304, 437, 433, 437, 433, 437, 433, 437, 1304, 437, 433, 437, 433,
    437, 1304, 437, 433, 437, 434, 436, 433, 437, 434, 436, 434, 436, 434, 436, 433,
    437, 433, 437, 434, 436, 1304, 437, 1305, 436, 1305, 436, 1305, 436, 1305, 436,
    1305, 436, 434, 436, 434, 436, 1305, 436, 1305, 436, 1305, 436, 434, 436, 1305,
    436, 1305, 436, 1306, 435, 1306, 435, 74393, 3515, 1736, 437, 433, 437, 1304,
    437, 433, 437, 433, 437, 433, 437, 433, 437, 433, 437, 433, 437, 433, 437, 434,
    436, 433, 437, 434, 436, 434, 436, 1304, 437, 434, 436, 434, 436, 434, 436, 434,
    436, 434, 436, 434, 436, 434, 436, 434, 436, 434, 436, 1305, 436, 434, 436, 434,
    436, 434, 436, 1305, 436, 434, 436, 434, 436, 1306, 435, 435, 435, 435, 435,
    435, 435, 435, 435, 435, 435, 435, 435, 435, 435, 436, 434, 435, 435, 1307, 434,
    1331, 410, 1307, 434, 1307, 434, 1330, 411, 1307, 434, 460, 410, 460, 410, 1331,
    410, 1331, 410, 1331, 410, 460, 410, 1331, 410, 1331, 410, 1331, 410, 1331, 410,
    74393, 3515, 1736, 437, 433, 437, 1304, 437, 433, 437, 433, 437, 433, 437, 433,
    437, 433, 437, 433, 437, 433, 437, 434, 436, 434, 436, 433, 437, 433, 437, 1304,
    437, 434, 436, 434, 436, 434, 437, 434, 436, 434, 436, 434, 436, 434, 436, 434,
    436, 434, 436, 1305, 436, 434, 436, 434, 436, 434, 436, 1305, 436, 435, 435,
    434, 436, 1305, 436, 434, 436, 435, 435, 435, 435, 435, 435, 435, 435, 435, 435,
    435, 435, 435, 435, 435, 435, 1307, 434, 1306, 435, 1307, 434, 1307, 434, 1307,
    434, 1331, 410, 460, 410, 460, 410, 1331, 410, 1331, 410, 1331, 410, 460, 410,
    1331, 410, 1331, 410, 1331, 410, 1331, 410,
};
static const uint8_t code_universal_off_rawCodes[] = {
    0x80, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
};
static const struct RawIrCode code_universal_off_rawCode = {
    freq_to_timerval(38000), 10, 3, code_universal_off_rawTimes, code_universal_off_rawCodes
};

// Power raw 2
static const uint32_t code_universal_power_raw2Times[] = {
    1221, 1171, 433, 566, 433, 881, 433, 2381, 433, 1486, 434, 565, 434, 1486, 433,
    1776, 433, 2380, 433, 565, 434, 2381, 433, 1170, 434, 87358, 1220, 1171, 433,
    566, 433, 883, 431, 2381, 433, 1486, 433, 567, 432, 1487, 432, 1775, 434, 2381,
    432, 566, 433, 2380, 434, 1171, 433, 86252, 1221, 1172, 432, 565, 434, 880, 435,
    2381, 433, 1486, 433, 565, 434, 1487, 432, 1776, 433, 2380, 434, 566, 433, 2379, 434, 1170, 434,
};
static const uint8_t code_universal_power_raw2Codes[] = {
    0x80, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
};
static const struct RawIrCode code_universal_power_raw2Code = {
    freq_to_timerval(38000), 10, 3, code_universal_power_raw2Times, code_universal_power_raw2Codes
};

// Universal codes arrays for IrCode and RawIrCode
static const IrCode *const UniversalParsedCodes[] = {
    &code_universal_samsungCode,
    &code_universal_grundigCode,
    &code_universal_lgCode,
    &code_universal_sonyCode,
    &code_universal_telefunkenCode,
    &code_universal_vizioCode,
    &code_universal_phillipsCode,
    &code_universal_medionCode,
    &code_universal_oppoCode,
    &code_universal_fetchCode,
    &code_universal_denverCode,
    &code_universal_xboxCode,
    &code_universal_platinumCode,
    &code_universal_hisenseCode,
    &code_universal_eliteluxCode,
    &code_universal_androidCode,
    &code_universal_sanyoCode,
    &code_universal_smartboardCode,
    &code_universal_remotesCode,
    &code_universal_bushCode,
    &code_universal_tlc_rokuCode,
    &code_universal_lg_projectorCode,
    &code_universal_power_onCode,
    &code_universal_power_offCode,
    &code_universal_szxlcomCode,
    &code_universal_digi_daysCode,
    &code_universal_amazonCode,
    &code_universal_nec01Code,
    &code_universal_nec013eCode,
    &code_universal_nec04f4Code,
    &code_universal_nec857cCode,
    &code_universal_nec837aCode,
    &code_universal_nec00f7Code,
    &code_universal_nec72ddCode,
    &code_universal_nec72dd2Code,
    &code_universal_nec04b9Code,
    &code_universal_nec00dfCode,
    &code_universal_nec00bfCode,
    &code_universal_necA0b7Code,
    &code_universal_nec00bf00Code,
    &code_universal_nec00fbCode,
    &code_universal_nec84e0Code,
    &code_universal_nec8605Code,
    &code_universal_nec4040Code,
    &code_universal_samsung3eCode,
    &code_universal_samsung0eCode,
    &code_universal_pioneerCode,
    &code_universal_rcaCode,
    &code_universal_rca_altCode,
};
static const uint8_t num_UniversalParsedCodes = sizeof(UniversalParsedCodes) / sizeof(UniversalParsedCodes[0]);

static const RawIrCode *const UniversalRawCodes[] = {
    &code_universal_most_tvsCode,
    &code_universal_panasonicCode,
    &code_universal_ehpCode,
    &code_universal_generic_fanCode,
    &code_universal_projector_freeCode,
    &code_universal_projector_onCode,
    &code_universal_projector_offCode,
    &code_universal_projector_menuCode,
    &code_universal_rokuCode,
    &code_universal_xiomiCode,
    &code_universal_power_rawCode,
    &code_universal_off_rawCode,
    &code_universal_power_raw2Code,
};
static const uint8_t num_UniversalRawCodes = sizeof(UniversalRawCodes) / sizeof(UniversalRawCodes[0]);


// ---- Generated deduped sweep arrays (unique waveforms only) ----
static const IrCode *const kTvbgWorldCodes[] = {
    &code_na000Code, &code_na001Code, &code_na002Code, &code_na003Code,
    &code_na004Code, &code_na005Code, &code_na006Code, &code_na007Code,
    &code_na008Code, &code_na009Code, &code_na010Code, &code_na011Code,
    &code_na012Code, &code_na013Code, &code_na014Code, &code_na015Code,
    &code_na016Code, &code_na017Code, &code_na018Code, &code_na019Code,
    &code_na020Code, &code_na021Code, &code_na022Code, &code_na023Code,
    &code_na024Code, &code_na025Code, &code_na026Code, &code_na027Code,
    &code_na028Code, &code_na029Code, &code_na030Code, &code_na031Code,
    &code_na032Code, &code_na033Code, &code_na034Code, &code_na035Code,
    &code_na036Code, &code_na037Code, &code_na038Code, &code_na039Code,
    &code_na040Code, &code_na041Code, &code_na042Code, &code_na043Code,
    &code_na044Code, &code_na045Code, &code_na046Code, &code_na047Code,
    &code_na048Code, &code_na049Code, &code_na050Code, &code_na051Code,
    &code_na052Code, &code_na053Code, &code_na054Code, &code_na055Code,
    &code_na056Code, &code_na057Code, &code_na058Code, &code_na059Code,
    &code_na060Code, &code_na061Code, &code_na062Code, &code_na063Code,
    &code_na064Code, &code_na065Code, &code_na066Code, &code_na067Code,
    &code_na068Code, &code_na069Code, &code_na070Code, &code_na071Code,
    &code_na072Code, &code_na073Code, &code_na074Code, &code_na075Code,
    &code_na076Code, &code_na077Code, &code_na078Code, &code_na079Code,
    &code_na080Code, &code_na081Code, &code_na082Code, &code_na083Code,
    &code_na084Code, &code_na085Code, &code_na086Code, &code_na087Code,
    &code_na088Code, &code_na089Code, &code_na090Code, &code_na091Code,
    &code_na092Code, &code_na093Code, &code_na094Code, &code_na095Code,
    &code_na096Code, &code_na097Code, &code_na098Code, &code_na099Code,
    &code_na100Code, &code_na101Code, &code_na102Code, &code_na103Code,
    &code_na104Code, &code_na105Code, &code_na106Code, &code_na107Code,
    &code_na108Code, &code_na109Code, &code_na110Code, &code_na111Code,
    &code_na112Code, &code_na113Code, &code_na114Code, &code_na115Code,
    &code_na116Code, &code_na117Code, &code_na118Code, &code_na119Code,
    &code_na120Code, &code_na121Code, &code_na122Code, &code_na123Code,
    &code_na124Code, &code_na125Code, &code_na126Code, &code_na127Code,
    &code_na128Code, &code_na129Code, &code_na130Code, &code_na131Code,
    &code_na132Code, &code_na133Code, &code_na134Code, &code_na135Code,
    &code_na136Code, &code_eu000Code, &code_eu001Code, &code_eu002Code,
    &code_eu004Code, &code_eu005Code, &code_eu006Code, &code_eu007Code,
    &code_eu008Code, &code_eu011Code, &code_eu012Code, &code_eu013Code,
    &code_eu015Code, &code_eu016Code, &code_eu017Code, &code_eu018Code,
    &code_eu019Code, &code_eu020Code, &code_eu021Code, &code_eu022Code,
    &code_eu024Code, &code_eu025Code, &code_eu026Code, &code_eu027Code,
    &code_eu028Code, &code_eu029Code, &code_eu030Code, &code_eu031Code,
    &code_eu032Code, &code_eu033Code, &code_eu034Code, &code_eu036Code,
    &code_eu037Code, &code_eu038Code, &code_eu039Code, &code_eu040Code,
    &code_eu041Code, &code_eu042Code, &code_eu043Code, &code_eu044Code,
    &code_eu045Code, &code_eu046Code, &code_eu047Code, &code_eu048Code,
    &code_eu049Code, &code_eu050Code, &code_eu051Code, &code_eu052Code,
    &code_eu053Code, &code_eu054Code, &code_eu055Code, &code_eu056Code,
    &code_eu058Code, &code_eu059Code, &code_eu060Code, &code_eu061Code,
    &code_eu062Code, &code_eu063Code, &code_eu064Code, &code_eu065Code,
    &code_eu066Code, &code_eu067Code, &code_eu068Code, &code_eu069Code,
    &code_eu070Code, &code_eu071Code, &code_eu072Code, &code_eu073Code,
    &code_eu074Code, &code_eu075Code, &code_eu076Code, &code_eu077Code,
    &code_eu078Code, &code_eu079Code, &code_eu080Code, &code_eu081Code,
    &code_eu082Code, &code_eu083Code, &code_eu084Code, &code_eu085Code,
    &code_eu086Code, &code_eu087Code, &code_eu088Code, &code_eu089Code,
    &code_eu090Code, &code_eu091Code, &code_eu092Code, &code_eu093Code,
    &code_eu094Code, &code_eu095Code, &code_eu096Code, &code_eu097Code,
    &code_eu098Code, &code_eu099Code, &code_eu100Code, &code_eu101Code,
    &code_eu102Code, &code_eu103Code, &code_eu104Code, &code_eu105Code,
    &code_eu106Code, &code_eu107Code, &code_eu108Code, &code_eu109Code,
    &code_eu110Code, &code_eu111Code, &code_eu112Code, &code_eu113Code,
    &code_eu114Code, &code_eu115Code, &code_eu116Code, &code_eu117Code,
    &code_eu118Code, &code_eu119Code, &code_eu120Code, &code_eu121Code,
    &code_eu122Code, &code_eu123Code, &code_eu124Code, &code_eu125Code,
    &code_eu126Code, &code_eu127Code, &code_eu128Code, &code_eu129Code,
    &code_eu130Code, &code_eu131Code, &code_eu132Code, &code_eu133Code,
    &code_eu134Code, &code_eu135Code, &code_eu136Code, &code_eu137Code,
    &code_eu138Code, &code_eu139Code, &code_eu140Code,
};
static const uint16_t kTvbgWorldCodesCount = sizeof(kTvbgWorldCodes) / sizeof(kTvbgWorldCodes[0]);

static const RawIrCode *const kTvbgWorldRawCodes[] = {
    &code_universal_most_tvsCode, &code_universal_panasonicCode, &code_universal_ehpCode, &code_universal_generic_fanCode,
    &code_universal_projector_freeCode, &code_universal_projector_onCode, &code_universal_projector_offCode, &code_universal_projector_menuCode,
    &code_universal_rokuCode, &code_universal_xiomiCode, &code_universal_power_rawCode, &code_universal_power_raw2Code,
};
static const uint16_t kTvbgWorldRawCodesCount = sizeof(kTvbgWorldRawCodes) / sizeof(kTvbgWorldRawCodes[0]);

// ================= Part 2: Flipper-IRDB modern codes (CC0) =================
// TV-B-Gone Part 2: modern TV power codes from Flipper-IRDB (CC0)
// Source: github.com/Lucaslhm/Flipper-IRDB TVs/ (406 files, 123 brands scanned)
// Deduped Power entries: 109 (76 parsed, 33 raw), 66 brands
// Parsed: send via IRremoteESP8266 protocol senders (NEC/NECext/Samsung32/RC5/RC6/SIRC/Kaseikyo/RCA/Pioneer/NEC42)
// Raw gaps capped at 65535us for uint16 sendRaw.
// Raw: sendRaw(data, len, frequency/1000)

struct TvbgParsed { const char* brand; const char* protocol; uint32_t address; uint32_t command; };
static const TvbgParsed kTvbgModernParsed[] = {
  {"AWA", "NECext", 0x0000DF00u, 0x0000E31Cu}, // AWA_MSDV3268O5D0.ir Power
  {"Akai", "NECext", 0x00007201u, 0x0000E11Eu}, // AKAI_ATE_22Y604W.ir Power
  {"Amazon", "NECext", 0x00007D02u, 0x0000B946u}, // FireTV_Omni_Series_4K.ir Power
  {"Android", "NEC", 0x00000001u, 0x00000040u}, // Android_TV_MXQ.ir Power
  {"Apex", "NECext", 0x00007F00u, 0x0000F50Au}, // APEX_LE4643T.ir Power
  {"BGH", "NECext", 0x0000BF00u, 0x0000FC03u}, // BGH_BLE2814D.ir Power
  {"Baird", "NEC", 0x00000001u, 0x00000010u}, // BAIRD_T15011DLEDDS_RC-6.ir Power
  {"Blitzwolf", "NECext", 0x0000B7A0u, 0x000016E9u}, // Blitzwolf_BWPCM2.ir Power
  {"Boulanger", "RCA", 0x0000000Fu, 0x00000054u}, // Essentiel_B_TV.ir Power
  {"Bush", "RC5", 0x00000001u, 0x0000000Cu}, // BUSH_TV_DLED32287HDCNTDFVP.ir Power
  {"Bush", "NEC", 0x00000008u, 0x000000D7u}, // BUSH_TV_VL32HDLED.ir Power
  {"CCE", "NEC", 0x00000004u, 0x00000040u}, // CCE_RC512_Remote.ir Power
  {"ContinentalEdison", "NECext", 0x00007F00u, 0x0000E11Eu}, // ContinentalEdison.ir Power
  {"ContinentalEdison", "NECext", 0x00007F00u, 0x0000EA15u}, // ContinentalEdison_CELD55SQLDV24B6.ir Power
  {"ContinentalEdison", "NEC", 0x00000040u, 0x0000000Bu}, // ContinentalEdison_CELED32JBL7.ir Power
  {"Crown", "RC5", 0x00000000u, 0x0000000Cu}, // Crown_RC647340.ir Power
  {"DYON", "NECext", 0x00004040u, 0x0000F50Au}, // DYON_Movie_Smart_32_XT.ir Power
  {"Daewoo", "NEC", 0x00000080u, 0x00000082u}, // Daewood_Parsed.ir Power
  {"Devant", "NECext", 0x0000BF00u, 0x0000F20Du}, // Devant_Unknown_Model.ir Power
  {"Disney", "NEC42", 0x00000100u, 0x00000012u}, // DISNEY_C1310ATV.ir Power
  {"Dynex", "NECext", 0x00000586u, 0x0000F00Fu}, // Dynex_DX-RC01A-12.ir Power
  {"Elements", "NEC", 0x00000020u, 0x00000052u}, // Elements_TV.ir Power
  {"Emerson", "NECext", 0x0000E084u, 0x0000DF20u}, // Emerson_32FNT004.ir Power
  {"Emerson", "NECext", 0x00002287u, 0x00001FE0u}, // Emerson_EWC13D4.ir Power
  {"Enseo", "NEC", 0x0000006Eu, 0x00000002u}, // Enseo.ir Power
  {"FPD", "NECext", 0x00004040u, 0x0000000Au}, // FPD_CG40-P3.ir Power
  {"Fetch", "NECext", 0x00004664u, 0x0000A25Du}, // Fetch_TV_Box_AUS.ir Power
  {"Fetch", "NECext", 0x00004664u, 0x0000FE01u}, // Fetch_TV_Box_AUS.ir TV Power
  {"Gigabyte", "NEC", 0x00000000u, 0x0000001Au}, // AORUS_Monitor.ir Power
  {"Grandin", "NEC", 0x00000080u, 0x00000012u}, // Grandin.ir Power
  {"Grandin", "NEC", 0x00000040u, 0x00000012u}, // Grandin_Unknown_Model.ir Power
  {"GuestTek", "NEC", 0x00000004u, 0x00000008u}, // GuestTek_Marriot_Hotel.ir Power
  {"Hitachi", "RC5", 0x00000003u, 0x0000000Cu}, // Hitachi_43140.ir Power
  {"Hitachi", "NEC", 0x00000050u, 0x00000012u}, // Hitachi_CLE-1031.ir Power
  {"Hitachi", "NEC", 0x00000050u, 0x00000017u}, // Hitachi_LE46H508.ir Power
  {"Hotels", "NECext", 0x00006969u, 0x0000FE01u}, // Hilton_Connected_Room_Remote.ir Power
  {"JVC", "Samsung32", 0x0000000Eu, 0x0000000Cu}, // JVC_LT-49HW97U.ir Power
  {"Kraft", "NECext", 0x00003E01u, 0x0000F50Au}, // KRAFT_KTV.ir Power
  {"LG", "NECext", 0x0000F404u, 0x0000F708u}, // LG_27GR95QE_TV.ir Power
  {"LodgeNet", "NECext", 0x00007C85u, 0x00007F80u}, // lodgenet_lrc3220.ir Power
  {"Magnavox", "NECext", 0x00007A83u, 0x00000008u}, // MAGNAVOX_RD0946T102.ir Power
  {"Manta", "NECext", 0x0000BF00u, 0x0000FF00u}, // Manta_TV.ir Power
  {"Manta", "NEC", 0x000000A0u, 0x0000005Fu}, // Manta_TV_2.ir Power
  {"Medion", "NEC", 0x00000019u, 0x00000018u}, // Medion_MD21302.ir Power
  {"Mivar", "NECext", 0x0000FB00u, 0x0000F50Au}, // Mivar_LCD_TV.ir Power
  {"NEC", "NEC", 0x00000038u, 0x00000001u}, // NEC_E425.ir Power
  {"Onn", "NECext", 0x0000C7EAu, 0x0000E817u}, // Onn_Roku_TV.ir Power
  {"Panasonic", "Kaseikyo", 0x00200280u, 0x000003D0u}, // N2QAYB001109.ir Power
  {"Panasonic", "Kaseikyo", 0x002002B0u, 0x000003D0u}, // Panasonic_N2QAYB000752_Full.ir Power2
  {"Panasonic", "Samsung32", 0x0000003Eu, 0x0000000Cu}, // Panasonic_TH-43HS550K.ir Power
  {"Philips", "NECext", 0x0000BD00u, 0x0000FE01u}, // Philips_22IT_TV_Monitor.ir Power
  {"Philips", "RC6", 0x00000000u, 0x0000000Cu}, // Philips_32PFL4208T.ir Power
  {"Pioneer", "Pioneer", 0x000000AAu, 0x0000001Cu}, // Pioneer_Kuro_PDP_LX508A.ir Power
  {"RCA", "RCA", 0x0000000Fu, 0x0000005Cu}, // RCA_CRK50A.ir Power_on_(3a)
  {"RCA", "RCA", 0x0000000Fu, 0x000000DCu}, // RCA_CRK50A.ir Power_off_(3b)
  {"Samsung", "Samsung32", 0x00000007u, 0x00000002u}, // Samsung.ir Power
  {"Samsung", "Samsung32", 0x00000007u, 0x00000098u}, // Samsung_AA59-00714A.ir Power off
  {"Samsung", "Samsung32", 0x00000007u, 0x000000E6u}, // Samsung_BN59-01315B.ir Power
  {"Sanyo", "NEC", 0x00000038u, 0x00000012u}, // Sanyo UR77EC2703-3.ir Power
  {"Sceptre", "SIRC", 0x00000001u, 0x00000015u}, // Sceptre_8142026670003C.ir Power
  {"Sceptre", "SIRC", 0x00000001u, 0x0000006Du}, // Sceptre_8142026670003C.ir Power2
  {"Sharp", "NEC", 0x00000028u, 0x0000000Bu}, // Sharp_g0684cesa_NES_TV.ir Power
  {"Silver", "NECext", 0x0000F700u, 0x0000F30Cu}, // Silver_LE410004.ir Power
  {"Soniq", "NECext", 0x0000DD72u, 0x0000F10Eu}, // Soniq_E32W13B.ir Power
  {"Soniq", "NECext", 0x0000DD72u, 0x0000EF10u}, // Soniq_QSP500TV6.ir Power
  {"Sony", "SIRC", 0x00000001u, 0x0000002Eu}, // Sony_Bravia_K-65XR70M2.ir PowerOn
  {"Sony", "SIRC", 0x00000001u, 0x0000002Fu}, // Sony_Bravia_K-65XR70M2.ir PowerOff
  {"Sony", "SIRC15", 0x00000030u, 0x00000015u}, // Sony_SFRTV5.ir 0Power
  {"Starwind", "NECext", 0x00007F00u, 0x00000CF3u}, // Starwind_TV.ir Power
  {"Strong", "NEC", 0x000000A0u, 0x0000001Cu}, // Strong_RCU-Z400N.ir Power
  {"Strong", "NEC", 0x00000001u, 0x0000001Cu}, // Strong_STR7004.ir Power
  {"Syntax-Brillian", "NECext", 0x0000B904u, 0x0000FF00u}, // SyntaxBrillian_Olevia232T.ir Power
  {"TCL", "NECext", 0x0000C7EAu, 0x00006897u}, // TCL_Roku_TV.ir Power
  {"Tevion", "NEC", 0x00000000u, 0x0000001Cu}, // Tevion_3221TS.ir Power
  {"Vitec", "NECext", 0x0000EDADu, 0x00004AB5u}, // Vitec_Exterity_IPTV.ir Power
};
static const uint16_t kTvbgModernParsedCount = 75;

// Brandt Brandt_B3228HD.ir Power freq=38000 duty=0.65535
static const uint16_t kTvbgRaw0[] = {9292,4518,635,522,635,522,635,523,634,523,662,494,664,494,663,1625,661,519,662,1602,660,1626,660,1650,636,1650,636,1651,635,1651,635,522,634,1653,633,524,633,1655,631,526,631,527,630,1657,630,527,630,527,630,527,630,1658,630,527,630,1658,630,1658,630,527,631,1658,629,1658,629,1658,629,40773,9295,2239,630,65535,9297,2241,630};
// Brandt Brandt_B3230HD_TV.ir Power freq=38000 duty=0.65535
static const uint16_t kTvbgRaw1[] = {9028,4480,593,1667,589,541,597,532,596,534,594,562,566,564,564,539,589,567,571,558,570,1663,594,1666,591,1696,571,1662,595,1666,591,1669,598,1662,595,562,566,563,565,539,589,567,571,1661,596,561,567,563,565,564,564,1669,598,1662,595,1691,566,1668,599,558,570,1663,594,1692,565,575,1669};
// Cadillac Escalade_TV.ir Escalade_tv_power freq=38000 duty=0.65535
static const uint16_t kTvbgRaw2[] = {176,65535,1091};
// Emerson Emerson_TC0910R.ir Power freq=38000 duty=0.33
static const uint16_t kTvbgRaw3[] = {3000,3000,780,750,780,2300,780,750,780,2300,780,750,780,750,780,750,780,2300,780,750,780,2300,780,750,780,750,780,2300,780,750,780,2300,780,750,780,2300,780,2300,780,2300,780,750,780,2300,780,750,780,2300,780,2300,780};
// GPX Gpx.ir Power freq=38000 duty=0.65535
static const uint16_t kTvbgRaw4[] = {337,1695,339,664,340,664,339,665,338,664,339,693,310,1695,339,1696,338,693,310,1697,337,666,337,693,310,693,310,1723,311,692,311,44457,309,1723,310,692,311,692,311,692,311,693,310,1723,310,694,334,669,334,1700,333,672,331,1703,330,1727,306,1704,330,697,306,1727,306,42378,309,1724,333,670,333,670,333,672,331,673,330,673,330,1704,329,1704,329,674,329,1727,306,698,305,698,305,698,305,1728,305,698,305,44436,309,1724,334,670,333,671,332,672,331,697,306,1728,306,674,329,697,306,1728,306,698,306,1728,306,1727,306,1728,305,698,305,1727,306,42378,309,1724,334,669,334,671,332,672,330,673,330,697,306,1703,330,1727,306,697,306,1727,306,697,306,698,305,697,306,1728,305,697,306,44431,309,1724,334,670,333,670,333,672,331,696,306,1727,306,697,306,697,306,1727,306,697,306,1727,306,1727,306,1727,306,697,306,1728,305,42373,309,1724,334,670,333,670,333,671,332,697,306,697,306,1727,305,1727,306,697,306,1728,305,697,306,697,306,697,306,1727,306,697,306,44427,309,1724,334,669,334,670,333,672,331,697,306,1728,306,697,306,697,306,1727,306,697,306,1727,306,1727,306,1727,306,697,306,1728,305};
// Grundig GRUNDIG_UNKNOWN.ir Power freq=38000 duty=0.65535
static const uint16_t kTvbgRaw5[] = {926,751,1760,756,922,756,921,782,897,782,897,783,897,784,897,784,897,1624,897,784,1736,787,895,65535,921,780,1734,784,896,783,894,785,895,784,895,784,895,785,895,784,896,1625,895,785,1735,787,896,65535,894,783,1732,763,917,783,896,783,896,784,895,784,895,785,894,785,897,1624,897,784,1734,786,897};
// Grundig Grundig_2.ir Power freq=38000 duty=0.65535
static const uint16_t kTvbgRaw6[] = {970,719,972,718,1822,718,944,747,920,771,921,799,893,802,893,799,893,1644,893,799,1767,770,918,65535,893,798,894,798,1768,772,915,778,913,779,913,804,888,807,888,804,888,1627,911,805,1737,801,888,65535,893,798,918,774,1766,775,913,780,912,780,912,779,913,783,912,780,912,1625,913,780,1763,777,912,65535,892,798,918,774,1766,776,912,780,911,780,912,780,912,783,912,780,912,1626,912,780,1762,801,888,65535,892,799,917,774,1766,775,913,780,912,780,912,779,913,783,912,781,911,1650,888,805,1738,801,887,65535,892,799,918,775,1765,800,888,804,888,804,888,804,888,808,888,804,888,1651,888,805,1738,801,888,65535,944,772,919,773,1767,774,914,778,914,778,914,778,914,781,915,777,915,1624,914,778,1766,774,914};
// Grundig Grundig_AndroidTV.ir Power freq=38000 duty=0.65535
static const uint16_t kTvbgRaw7[] = {872,800,873,797,1723,808,875,798,875,827,873,772,900,799,873,799,873,1614,873,800,1718,816,867,65535,844,828,844,828,1744,786,845,828,845,828,845,828,845,828,844,828,845,1643,844,828,1693,838,844};
// Grundig Grundig_TP750C.ir Power freq=38000 duty=0.65535
static const uint16_t kTvbgRaw8[] = {568,2595,570,485,569,485,570,485,570,485,570,486,569,485,570,485,570,484,571,484,571,19818,570,2596,569,1013,1098,1011,570,486,569,485,570,485,570,487,568,484,571,485,570,65535,620,2545,620,962,1149,960,621,434,621,434,621,434,621,435,620,436,618,435,620,65535,621,2543,621,433,622,433,622,434,621,433,621,434,621,435,620,432,622,432,623,433,621};
// Grundig Grundig_TP800.ir Power freq=38000 duty=0.65535
static const uint16_t kTvbgRaw9[] = {604,2557,605,452,604,451,605,451,605,454,602,452,604,450,606,450,606,452,604,452,604,19746,603,2558,604,976,1132,974,604,452,604,452,604,451,605,451,605,451,606,451,605,65535,602,2559,603,453,603,454,602,453,603,453,604,452,604,452,604,453,603,453,603,453,603};
// Hisense Hisense_EN_33926A.ir Power freq=38000 duty=0.65535
static const uint16_t kTvbgRaw10[] = {9021,4377,655,452,654,452,654,1567,654,453,653,453,653,453,652,454,651,455,651,1568,654,1569,653,455,651,1570,652,1570,652,1570,652,1571,651,1572,649,480,626,481,624,482,623,1599,623,483,623,484,622,484,622,484,622,1601,621,1601,621,1601,621,484,622,1601,621,1601,621,1601,621,1601,621,39912,8910,2137,622,65535,8933,2137,622,65535,8934,2137,622,65535,8934,2137,622,65535,8934,2137,622,65535,8933,2137,622,65535,8933,2138,621,65535,8932,2138,621,65535,8933,2138,621,65535,8933,2137,622};
// Hisense Hisense_ER22601A.ir Power freq=38000 duty=0.65535
static const uint16_t kTvbgRaw11[] = {976,723,1776,796,925,804,897,804,897,803,897,803,897,803,897,803,922,1610,919,783,1767,807,914,65535,921,778,1769,805,916,786,914,788,913,787,914,787,914,788,913,811,890,1617,914,787,1764,832,889,65535,920,778,1768,804,916,786,914,786,914,786,914,786,914,786,915,786,915,1616,915,786,1763,809,913};
// JVC JVC_RMT-JR01.ir Power freq=38000 duty=0.65535
static const uint16_t kTvbgRaw12[] = {8510,4237,528,1592,528,1592,528,526,529,526,529,526,529,526,529,526,529,527,528,1591,529,1591,529,1592,528,527,528,1590,530,526,529,526,529,525,528,22533,529,1590,529,1592,528,526,529,526,529,526,529,526,529,526,529,526,529,1592,528,1591,555,1564,556,500,555,1565,554,500,529,526,529,524,529};
// NEC NEC.ir Power freq=38000 duty=0.65535
static const uint16_t kTvbgRaw13[] = {8073,3997,524,502,495,505,492,1508,498,503,494,1505,501,1500,495,1504,491,1510,496,3988,522,502,495,1505,501,501,496,504,493,1507,499,502,495,1505,501,501,496,18806,8072,3997,524,502,495,505,492,1507,499,502,495,1505,490,1509,497,1504,491,1510,496,3988,522,502,495,1505,501,500,497,503,494,1506,500,501,496,1504,491,510,498,18806,8072,3998,523,503,494,506,491,1509,497,504,493,1506,499,1501,494,1506,500,1502,493,3989,522,504,493,1507,499,502,495,505,492,1508,498,503,494,1506,499,502,495,18807,8072,3998,523,503,494,506,491,1509,497,504,493,1506,500,1501,494,1506,500,1502,493,3989,521,503,494,1506,500,502,495,505,492,1508,498,503,494,1506,500,502,495,18807,8072,3998,523,502,495,505,492,1508,498,503,494,1505,501,1500,495,1504,491,1510,496,3988,523,502,495,1505,501,501,496,503,494,1506,500,501,496,1504,491,510,498};
// Planar Planar_EP5814K_raw.ir POWER freq=38000 duty=0.33
static const uint16_t kTvbgRaw14[] = {9019,4497,579,552,579,552,579,552,579,552,579,552,579,552,579,1683,579,552,579,1683,579,1683,579,1683,579,1683,579,552,579,1683,579,552,579,1683,579,552,579,552,579,1683,579,1683,579,1683,579,552,579,552,579,552,579,1683,579,1683,579,552,579,552,579,552,579,1683,579,1683,579,1683,579};
// RCA RCA_P46731AT_TV.ir Power freq=38000 duty=0.65535
static const uint16_t kTvbgRaw15[] = {182,7827,172,2332,177,2328,181,2323,176,2330,179,1309,175,1331,174,2331,178,1328,177,2328,181,1307,177,2327,182,1325,180,1326,179,1309,176,1331,174,1332,173,2333,176,2310,178,1328,177,2328,181,1325,180,2306,182,1325,180,2325,174,8340,183,7825,175,2330,179,2326,173,2333,176,2310,178,1328,177,1329,176,2329,180,1308,176,2329,180,1326,179,2326,173,1334,182,1306,179,1328,177,1329,176,1312,183,2322,177,2329,180,1326,179,2325,174,1315,180,2326,173,1333,183,2323,176,8339,183,7824,175,2330,179,2307,181,2324,175,2331,178,1328,177,1330,175,2311,177,1329,176,2329,180,1326,179,2327,182,1305,179,1328,177,1328,177,1311,173,1334,182,2323,176,2330,179,1326,571,1916,180,1327,178,2325,587,920,575,1930,579};
// RCA RCA_RokuTV_RTR4061-B-CA.ir Power freq=38000 duty=0.65535
static const uint16_t kTvbgRaw16[] = {9047,4385,682,474,682,1578,708,476,679,1581,706,477,679,1582,705,1582,705,1582,678,1583,679,1607,679,1582,678,478,679,478,678,477,679,1582,705,1582,679,1583,679,1608,704,1582,705,478,678,1582,705,478,678,478,678,478,679,477,679,478,679,478,678,1582,705,478,678,1583,704,1582,705,1582,679,39574,9073,4387,679,478,678,1583,679,503,677,1584,705,478,678,1582,705,1582,705,1582,705,1582,705,1582,705,1582,678,479,677,479,678,479,677,1583,679,1608,704,1582,705,1582,705,1582,705,478,678,1583,704,478,678,478,678,1582,680,478,703,453,704,453,703,1557,703,480,676,1584,704,1583,704,478,678};
// Samsung Samsung_HQ24ED470AK.ir Power freq=38000 duty=0.65535
static const uint16_t kTvbgRaw17[] = {4499,4472,566,1662,565,1664,563,1665,562,565,538,564,539,562,541,560,543,558,545,1683,544,1658,569,1686,541,559,544,557,536,565,538,563,540,561,542,559,544,1684,543,558,545,556,537,564,539,562,541,560,543,558,545,1684,543,558,545,1683,544,1684,543,1660,567,1688,539,1689,538,1664,563,565,538,563,540,561,542,559,544,42973,4495,4472,566,1662,565,1663,564,1664,563,564,539,562,541,560,543,558,545,556,537,1691,536,1691,536,1666,572,555,538,564,539,561,542,559,544,557,536,565,538,1689,538,563,540,560,543,558,545,555,538,563,540,561,542,1686,541,559,544,1684,543,1684,543,1658,569,1685,542,1686,541,1660,567,559,544,557,536,565,538,563,540,42959,4499,4466,562,1666,572,1656,571,1656,571,556,537,564,539,562,541,559,544,556,537,1691,536,1690,537,1664,563,564,539,562,541,560,543,557,536,565,538,563,540,1688,539,561,542,559,544,556,537,564,539,562,541,560,543,1684,543,558,545,1682,545,1683,544,1657,570,1684,543,1659,568,1659,568,559,544,557,536,565,538,563,540,42955,4503,4463,565,1663,564,1663,564,1664,563,563,540,561,542,558,545,556,537,564,539,1688,539,1688,539,1662,565,562,541,559,544,557,536,565,538,563,540,560,543,1685,542,559,544,556,537,564,539,562,541,559,544,557,536,1692,535,565,538,1690,537,1690,537,1664,563,1691,536,1666,572,1656,571,556,537,564,539,562,541,559,544};
// Samsung Samsung_LE37S71B.ir Power freq=38000 duty=0.65535
static const uint16_t kTvbgRaw18[] = {4567,4475,732,1555,703,1608,705,1608,705,478,676,460,669,507,651,506,649,508,621,1640,672,1616,673,1639,674,508,648,508,648,508,647,485,644,511,647,508,648,1639,674,508,649,508,647,485,645,511,647,508,648,509,647,1639,674,509,647,1613,673,1641,673,1640,673,1640,672,1617,671,1640,673,48544,4566,4505,648,1639,674,1639,674,1639,647,510,648,508,648,509,648,508,648,508,648,1639,647,1642,673,1639,674,508,648,509,648,508,647,485,645,511,647,509,647,1640,673,509,647,509,646,486,643,511,647,509,647,509,647,1640,673,509,647,1615,672,1640,673,1640,673};
// Sharp Sharp_13VT-L100.ir Power freq=38000 duty=0.65535
static const uint16_t kTvbgRaw19[] = {264,1848,264,792,264,792,264,792,264,792,264,792,264,1848,264,1848,264,792,264,1848,264,792,264,792,264,792,264,1848,264,792,264,43560,264,1848,264,792,264,792,264,792,264,792,264,1848,264,792,264,792,264,1848,264,792,264,1848,264,1848,264,1848,264,792,264,1848,264,43560};
// Sharp Sharp_Aquos_JP.ir Power freq=38000 duty=0.65535
static const uint16_t kTvbgRaw20[] = {3381,1656,439,401,438,1239,439,401,438,1240,439,401,438,1239,440,401,438,1239,440,400,439,1238,440,401,438,1239,440,1240,438,426,438,1240,439,400,439,1240,439,1240,438,1240,438,1240,438,401,438,401,438,402,437,1242,436,402,437,1242,437,402,437,403,436,1242,437,402,437,403,436,403,436,403,436,1242,437,1242,437,403,436,1242,437,403,436,403,436,403,436,1242,437,403,436,403,436,403,436,1243,436,403,436,1242,437,1242,437};
// Sharp Sharp_Aquos_JP.ir Pvr_power freq=38000 duty=0.65535
static const uint16_t kTvbgRaw21[] = {3387,1650,441,398,441,1238,439,400,440,1238,441,372,468,1237,442,371,470,1236,441,399,440,1238,441,397,441,1238,440,1238,441,398,440,1238,440,400,440,1239,440,1238,441,1239,440,1238,441,373,467,377,461,373,468,1237,442,398,441,1238,440,376,464,399,439,1241,439,399,439,400,440,399,440,376,464,399,439,400,439,400,440,400,438,400,440,400,439,375,465,1238,441,1239,440,399,439,1239,440,399,440,400,439,372,469,372,467};
// Sharp Sharp_LC-42LB261U.ir Power freq=38000 duty=0.65535
static const uint16_t kTvbgRaw22[] = {278,1811,277,788,246,794,250,764,280,786,248,792,252,1813,275,1815,273,791,253,1812,276,789,255,785,249,791,253,1812,276,789,255,45322,280,1809,279,786,248,766,278,788,246,794,250,1815,273,792,252,788,246,1819,280,785,249,1817,271,1819,280,1810,278,787,247,1818,281,43217,274,1818,270,794,250,764,280,786,248,792,252,788,256,1809,279,1811,277,788,246,1819,280,785,249,766,278,762,272,1819,280,785,248};
// Sharp Sharp_LC-RC1-16.ir Power freq=38000 duty=0.65535
static const uint16_t kTvbgRaw23[] = {352,1747,353,694,354,694,353,694,354,694,354,693,354,1747,354,1745,355,693,355,1746,354,693,355,691,357,691,356,1745,355,689,356,46388,358,1740,359,689,358,688,360,689,358,689,359,1741,358,688,359,689,359,1741,358,691,356,1743,356,1743,356,1742,357,690,357,1741,356,44286,261,1839,260,786,262,786,262,785,263,785,263,786,262,1838,262,1838,262,786,262,1839,261,786,262,784,264,787,261,1837,263,783,262,46491,261,1839,261,786,262,786,262,786,261,786,262,1839,261,786,262,786,262,1839,261,786,262,1838,262,1838,262,1838,262,786,262,1835,262};
// Sharp Sharp_TV2.ir Power freq=38000 duty=0.65535
static const uint16_t kTvbgRaw24[] = {277,1806,274,775,281,776,279,770,275,774,281,768,277,1814,277,1806,274,775,280,1803,277,780,276,773,282,766,279,1831,249,781,274,45962,281,1803,277,771,274,783,273,802,253,770,275,1834,257,801,255,768,277,1807,273,775,280,1811,280,1804,276,1806,274,774,282,1811,280,43887,275,1809,282,767,278,779,276,799,256,766,279,771,274,1843,248,1810,281,767,278,1806,274,782,274,776,279,796,249,1807,273,784,282,45962,279,1804,276,772,273,784,282,768,277,798,247,1836,255,802,253,796,249,1808,283,766,279,1813,278,1805,275,1808,272,776,279,1813,278,43890,282,1801,279,769,276,781,274,775,280,769,276,773,283,1834,257,1801,279,769,276,1808,272,784,282,767,278,772,273,1810,281,776,279};
// Sharp Sharp_tv.ir Power freq=38000 duty=0.65535
static const uint16_t kTvbgRaw25[] = {195,1833,300,766,280,760,275,790,276,737,309,731,304,1801,301,1804,309,731,304,1801,270,795,282,758,277,762,273,1832,270,769,246,45851,326,1780,302,739,307,785,282,732,303,736,310,1795,307,732,303,763,303,1775,307,733,334,1798,273,1832,270,1810,251,814,273,1780,281,43762,302,1804,309,758,277,737,330,762,284,730,305,734,301,1803,310,1796,306,733,302,1829,273,767,279,734,301,791,275,1804,278,762,253,45870,307,1798,304,763,272,767,279,787,279,760,275,1829,284,730,305,734,301,1804,309,757,278,1827,275,1804,278,1828,274,765,270,1835,278,43740,303,1776,306,787,279,760,275,765,281,759,307,758,277,1775,307,1799,303,736,299,1832,281,759,276,763,304,736,299,1832,281,733,302,45820,306,1800,302,764,282,758,277,788,278,762,284,1821,281,732,303,736,310,1796,307,733,302,1829,273,1806,276,1830,272,767,268,1837,245,43772,302,1778,304,789,277,762,284,756,279,786,249,765,301,1777,336,1770,301,764,282,1824,278,761,274,765,301,738,308,1824,278,761,274};
// Symphonic Symphonic_ST424FF.ir Power freq=36700 duty=0.65535
static const uint16_t kTvbgRaw26[] = {3488,3488,872,2616,872,872,872,872,872,2616,872,872,872,2616,872,872,872,872,872,872,872,872,872,872,872,2616,872,872,872,2616,872,2616,872,872,872,2616,872,872,872,2616,872,2616,872,2616,872,2616,872,2616,872,872,872,34008};
// Telekom Telekom_Entertain.ir Power freq=38000 duty=0.65535
static const uint16_t kTvbgRaw27[] = {328,605,321,283,643,290,313,589,316,287,639,596,642,589,316,285,318,285,641,591,637,294,309,587,328};
// Toshiba Toshiba_CT_847.ir Power freq=38000 duty=0.65535
static const uint16_t kTvbgRaw28[] = {618,4978,620,4979,619,379,620,3980,617,380,619,3979,519,5082,515,480,519,4080,518,5080,517,481,518,4079,519,5080,518,5080,518,481,518,65535,518,5081,517,5079,519,480,519,4080,518,480,519,4080,518,5080,517,481,518,4079,519,5080,517,481,518,4080,518,5080,518,5079,519,481,518,65535,542,5054,543,5055,543,456,543,4055,543,456,543,4057,541,5055,543,456,543,4056,542,5055,542,456,543,4056,542,5055,542,5055,543,456,543};
// Vizio Vizio_D32FM-K01.ir Power freq=38000 duty=0.65535
static const uint16_t kTvbgRaw29[] = {9219,4484,662,469,661,469,661,1627,660,471,658,474,656,499,631,499,631,499,631,1657,630,1657,631,500,630,1657,631,1657,631,1657,630,1657,631,1657,631,500,630,500,630,500,630,1657,630,500,631,500,630,500,631,500,630,1657,630,1658,630,1657,631,500,630,1657,631,1658,630,1658,630,1658,630,40107,9106,2202,631};
// Vizio Vizio_XRT140R.ir Power freq=38000 duty=0.65535
static const uint16_t kTvbgRaw30[] = {9016,4408,603,512,602,512,629,1599,686,428,630,483,630,484,629,485,628,492,627,1604,625,1605,624,491,623,1630,599,1631,598,1631,598,1631,598,1636,599,515,599,515,599,515,599,1631,599,515,599,515,599,515,599,521,599,1631,599,1631,599,1631,598,515,599,1631,598,1631,598,1631,598,1632,598,39999,9016,2166,626,65535,9012,2168,625,65535,9013,2167,626};
// Zenith Zenith_SC3492Z.ir Power freq=38000 duty=0.65535
static const uint16_t kTvbgRaw31[] = {611,386,612,3984,612,4984,612,387,611,3985,612,387,611,3986,611,4985,611,387,611,3986,611,4985,611,387,611,3986,610,4987,609,4985,611,389,609};
// Zenith Zenith_tv.ir Power freq=38000 duty=0.65535
static const uint16_t kTvbgRaw32[] = {561,442,562,4055,591,5032,592,413,591,4026,593,411,593,4026,593,5030,618,387,617,4001,592,5032,591,440,564,4028,591,5033,590,5034,589,440,563};
struct TvbgRaw { const char* brand; uint16_t khz; const uint16_t* data; uint16_t len; };
static const TvbgRaw kTvbgModernRaw[] = {
  {"Brandt", 38, kTvbgRaw0, 75},
  {"Brandt", 38, kTvbgRaw1, 67},
  {"Cadillac", 38, kTvbgRaw2, 3},
  {"Emerson", 38, kTvbgRaw3, 51},
  {"GPX", 38, kTvbgRaw4, 255},
  {"Grundig", 38, kTvbgRaw5, 71},
  {"Grundig", 38, kTvbgRaw6, 167},
  {"Grundig", 38, kTvbgRaw7, 47},
  {"Grundig", 38, kTvbgRaw8, 83},
  {"Grundig", 38, kTvbgRaw9, 63},
  {"Hisense", 38, kTvbgRaw10, 107},
  {"Hisense", 38, kTvbgRaw11, 71},
  {"JVC", 38, kTvbgRaw12, 69},
  {"NEC", 38, kTvbgRaw13, 189},
  {"Planar", 38, kTvbgRaw14, 67},
  {"RCA", 38, kTvbgRaw15, 155},
  {"RCA", 38, kTvbgRaw16, 135},
  {"Samsung", 38, kTvbgRaw17, 303},
  {"Samsung", 38, kTvbgRaw18, 129},
  {"Sharp", 38, kTvbgRaw19, 64},
  {"Sharp", 38, kTvbgRaw20, 99},
  {"Sharp", 38, kTvbgRaw21, 99},
  {"Sharp", 38, kTvbgRaw22, 95},
  {"Sharp", 38, kTvbgRaw23, 127},
  {"Sharp", 38, kTvbgRaw24, 159},
  {"Sharp", 38, kTvbgRaw25, 223},
  {"Symphonic", 36, kTvbgRaw26, 52},
  {"Telekom", 38, kTvbgRaw27, 25},
  {"Toshiba", 38, kTvbgRaw28, 95},
  {"Vizio", 38, kTvbgRaw29, 71},
  {"Vizio", 38, kTvbgRaw30, 79},
  {"Zenith", 38, kTvbgRaw31, 33},
  {"Zenith", 38, kTvbgRaw32, 33},
};
static const uint16_t kTvbgModernRawCount = 33;

// ================= Part 3: probonopd/irdb TV power (extra brands) =================
// Source: github.com/probonopd/irdb codes/*/TV + LED_TV (95 files scanned,
// 123 power rows, deduped by protocol/device/subdevice/function).
// Stored exactly as irdb protocol/device/subdevice/function; render via
// MakeHex/IRP protocol definitions. Some may duplicate Part 1/2 waveforms
// under a different protocol name — stop-on-response sweep recommended.
struct TvbgIrdb { const char* brand; const char* name; const char* protocol; int16_t device; int16_t subdevice; uint16_t function; };
static const TvbgIrdb kTvbgIrdb[] = {
  {"ANITECH", "KEY_POWER", "RC5", 0, -1, 12}, // ANITECH/TV/0,-1.csv
  {"AOC", "KEY_POWER", "NEC", 0, 189, 1}, // AOC/TV/0,189.csv
  {"Coby", "POWER", "NEC1", 0, 127, 10}, // Coby/TV/0,127.csv
  {"Daewoo", "CODE1 POWER OFF", "Proton", 20, -1, 21}, // Daewoo/TV/20,-1.csv
  {"Daewoo", "CODE2 POWER ON", "NEC1", 4, -1, 8}, // Daewoo/TV/4,-1.csv
  {"Daewoo", "CODE3 POWER OFF", "NECx1", 6, 6, 15}, // Daewoo/TV/6,6.csv
  {"Dell", "POWER", "MCE", 0, 28, 1}, // Dell/TV/0,28.csv
  {"Dwin", "POWER OFF", "RCA(Old)", 15, -1, 117}, // Dwin/TV/15,-1.csv
  {"Dwin", "POWER ON", "RCA(Old)", 15, -1, 119}, // Dwin/TV/15,-1.csv
  {"Emerson", "POWER", "NEC1", 0, -1, 31}, // Emerson/TV/0,-1.csv
  {"Emerson", "POWER", "NEC1", 135, 34, 224}, // Emerson/TV/135,34.csv
  {"Fast", "POWER-A", "RC5", 28, -1, 12}, // Fast/TV/28,-1.csv
  {"Fisher", "POWER", "NEC2", 56, -1, 18}, // Fisher/TV/56,-1.csv
  {"Fujitsu", "POWER - ON", "Fujitsu", 132, -1, 1}, // Fujitsu/TV/132,-1.csv
  {"Fujitsu", "POWER - OFF", "Fujitsu", 132, -1, 2}, // Fujitsu/TV/132,-1.csv
  {"GE", "POWER", "RCA-38", 15, -1, 42}, // GE/TV/15,-1.csv
  {"GE", "POWER", "RCA", 15, -1, 42}, // GE/TV/15,-1.csv
  {"GE", "POWER ON", "RCA", 15, -1, 58}, // GE/TV/15,-1.csv
  {"GE", "POWER OFF", "RCA", 15, -1, 59}, // GE/TV/15,-1.csv
  {"Grundig", "POWER", "Blaupunkt", 0, -1, 2}, // Grundig/TV/0,-1.csv
  {"Hewlett Packard", "POWER", "MCE", 18, 17, 12}, // Hewlett Packard/TV/18,17.csv
  {"Hewlett Packard", "POWER ON", "MCE", 2, 17, 0}, // Hewlett Packard/TV/2,17.csv
  {"Hewlett Packard", "POWER OFF", "MCE", 2, 17, 1}, // Hewlett Packard/TV/2,17.csv
  {"Hitachi", "POWER", "NEC1", 12, 251, 149}, // Hitachi/TV/12,251.csv
  {"Hitachi", "POWER", "NEC1", 80, -1, 23}, // Hitachi/TV/80,-1.csv
  {"Hitachi", "POWER ON", "NEC1", 80, -1, 62}, // Hitachi/TV/80,-1.csv
  {"Hitachi", "POWER OFF", "NEC1", 80, -1, 63}, // Hitachi/TV/80,-1.csv
  {"Hitachi", "POWER ON", "NEC1", 80, 173, 1}, // Hitachi/TV/80,173.csv
  {"Hitachi", "POWER OFF", "NEC1", 80, 173, 2}, // Hitachi/TV/80,173.csv
  {"Insignia", "POWER", "NEC1", 134, 5, 15}, // Insignia/TV/134,5.csv
  {"JVC", "POWER", "JVC", 3, -1, 23}, // JVC/TV/3,-1.csv
  {"JVC", "POWER OFF", "JVC", 3, -1, 26}, // JVC/TV/3,-1.csv
  {"JVC", "POWER ON", "JVC", 3, -1, 29}, // JVC/TV/3,-1.csv
  {"JVC", "POWER OFF", "JVC", 31, -1, 218}, // JVC/TV/31,-1.csv
  {"JVC", "POWER ON", "JVC", 31, -1, 221}, // JVC/TV/31,-1.csv
  {"LG", "POWER", "NEC1", 1, 1, 28}, // LG/TV/1,1.csv
  {"LG", "POWER ON", "NEC1", 4, -1, 196}, // LG/TV/4,-1.csv
  {"LG", "POWER OFF", "NEC1", 4, -1, 197}, // LG/TV/4,-1.csv
  {"Loewe", "POWER ON", "RC5", 0, -1, 14}, // Loewe/TV/0,-1.csv
  {"Loewe", "POWER OFF", "RC5", 0, -1, 18}, // Loewe/TV/0,-1.csv
  {"Loewe", "POWER ON", "RC5", 0, -1, 22}, // Loewe/TV/0,-1.csv
  {"Loewe", "POWER OFF", "RC5", 0, -1, 25}, // Loewe/TV/0,-1.csv
  {"Loewe", "POWER: OFF", "RC5", 0, -1, 34}, // Loewe/TV/0,-1.csv
  {"Marantz", "POWER ON/OFF", "G.I.Cable", 0, -1, 10}, // Marantz/TV/0,-1.csv
  {"Marantz", "POWER ON", "RC5", 0, -1, 63}, // Marantz/TV/0,-1.csv
  {"Marantz", "POWER ON", "NEC1", 24, -1, 8}, // Marantz/TV/24,-1.csv
  {"Marantz", "POWER OFF", "NEC1", 24, 24, 192}, // Marantz/TV/24,24.csv
  {"Marantz", "POWER ON", "NEC1", 24, 247, 8}, // Marantz/TV/24,247.csv
  {"Marantz", "POWER OFF", "NEC1", 24, 247, 20}, // Marantz/TV/24,247.csv
  {"Mitsubishi", "POWER", "Sharp", 1, -1, 22}, // Mitsubishi/TV/1,-1.csv
  {"Mitsubishi", "POWER", "Mitsubishi", 71, -1, 2}, // Mitsubishi/TV/71,-1.csv
  {"Mitsubishi", "POWER ON", "Mitsubishi", 71, -1, 66}, // Mitsubishi/TV/71,-1.csv
  {"Mitsubishi", "POWER OFF", "Mitsubishi", 71, -1, 74}, // Mitsubishi/TV/71,-1.csv
  {"NET TV", "POWER", "Proton", 2, -1, 14}, // NET TV/TV/2,-1.csv
  {"Panasonic", "POWER TOGGLE", "Panasonic", 128, 0, 61}, // Panasonic/TV/128,0.csv
  {"Panasonic", "POWER ON", "Panasonic", 128, 0, 62}, // Panasonic/TV/128,0.csv
  {"Panasonic", "POWER OFF", "Panasonic", 128, 0, 63}, // Panasonic/TV/128,0.csv
  {"Pioneer", "POWER", "Pioneer", 170, -1, 28}, // Pioneer/TV/170,-1.csv
  {"Proscan", "POWER ON", "RCA-38", 15, -1, 58}, // Proscan/TV/15,-1.csv
  {"Proscan", "POWER OFF", "RCA-38", 15, -1, 59}, // Proscan/TV/15,-1.csv
  {"Proton", "POWER", "Proton", 17, -1, 8}, // Proton/TV/17,-1.csv
  {"Proton", "POWER", "Proton", 3, -1, 0}, // Proton/TV/3,-1.csv
  {"Samsung", "POWER", "NECx2", 7, 7, 2}, // Samsung/TV/7,7.csv
  {"Sanyo", "POWER", "NEC1", 56, -1, 18}, // Sanyo/TV/56,-1.csv
  {"Seleco", "POWER", "Barco", 0, -1, 1}, // Seleco/TV/0,-1.csv
  {"Sony", "POWER ON/OFF", "Sony12", 1, -1, 21}, // Sony/TV/1,-1.csv
  {"Sony", "POWER ON", "Sony12", 1, -1, 46}, // Sony/TV/1,-1.csv
  {"Sony", "POWER OFF", "Sony12", 1, -1, 47}, // Sony/TV/1,-1.csv
  {"Sony", "POWER ON", "Sony15", 84, -1, 46}, // Sony/TV/84,-1.csv
  {"Sony", "POWER OFF", "Sony15", 84, -1, 47}, // Sony/TV/84,-1.csv
  {"Symphonic", "POWER", "Emerson", 41, -1, 32}, // Symphonic/TV/41,-1.csv
  {"Toshiba", "POWER", "NEC1", 64, -1, 18}, // Toshiba/TV/64,-1.csv
  {"Toshiba", "POWER ON", "NEC", 64, -1, 126}, // Toshiba/TV/64,-1.csv
  {"Toshiba", "POWER OFF", "NEC", 64, -1, 127}, // Toshiba/TV/64,-1.csv
  {"Zenith", "POWER", "Zenith", 5, 1, 14}, // Zenith/TV/5,1.csv
};
static const uint16_t kTvbgIrdbCount = sizeof(kTvbgIrdb) / sizeof(kTvbgIrdb[0]);

// Brand/model metadata parallel to kTvbgWorldCodes / kTvbgWorldRawCodes.
// NA/EU source has no brand/model -> "unknown"; universal name kept as brand.
struct TvbgMeta { const char* brand; const char* model; };
static const TvbgMeta kTvbgWorldCodesMeta[] = {
  {"unknown", "unknown (NA list 000)"}, // code_na000Code
  {"unknown", "unknown (NA list 001)"}, // code_na001Code
  {"unknown", "unknown (NA list 002)"}, // code_na002Code
  {"unknown", "unknown (NA list 003)"}, // code_na003Code
  {"unknown", "unknown (NA list 004)"}, // code_na004Code
  {"unknown", "unknown (NA list 005)"}, // code_na005Code
  {"unknown", "unknown (NA list 006)"}, // code_na006Code
  {"unknown", "unknown (NA list 007)"}, // code_na007Code
  {"unknown", "unknown (NA list 008)"}, // code_na008Code
  {"unknown", "unknown (NA list 009)"}, // code_na009Code
  {"unknown", "unknown (NA list 010)"}, // code_na010Code
  {"unknown", "unknown (NA list 011)"}, // code_na011Code
  {"unknown", "unknown (NA list 012)"}, // code_na012Code
  {"unknown", "unknown (NA list 013)"}, // code_na013Code
  {"unknown", "unknown (NA list 014)"}, // code_na014Code
  {"unknown", "unknown (NA list 015)"}, // code_na015Code
  {"unknown", "unknown (NA list 016)"}, // code_na016Code
  {"unknown", "unknown (NA list 017)"}, // code_na017Code
  {"unknown", "unknown (NA list 018)"}, // code_na018Code
  {"unknown", "unknown (NA list 019)"}, // code_na019Code
  {"unknown", "unknown (NA list 020)"}, // code_na020Code
  {"unknown", "unknown (NA list 021)"}, // code_na021Code
  {"unknown", "unknown (NA list 022)"}, // code_na022Code
  {"unknown", "unknown (NA list 023)"}, // code_na023Code
  {"unknown", "unknown (NA list 024)"}, // code_na024Code
  {"unknown", "unknown (NA list 025)"}, // code_na025Code
  {"unknown", "unknown (NA list 026)"}, // code_na026Code
  {"unknown", "unknown (NA list 027)"}, // code_na027Code
  {"unknown", "unknown (NA list 028)"}, // code_na028Code
  {"unknown", "unknown (NA list 029)"}, // code_na029Code
  {"unknown", "unknown (NA list 030)"}, // code_na030Code
  {"unknown", "unknown (NA list 031)"}, // code_na031Code
  {"unknown", "unknown (NA list 032)"}, // code_na032Code
  {"unknown", "unknown (NA list 033)"}, // code_na033Code
  {"unknown", "unknown (NA list 034)"}, // code_na034Code
  {"unknown", "unknown (NA list 035)"}, // code_na035Code
  {"unknown", "unknown (NA list 036)"}, // code_na036Code
  {"unknown", "unknown (NA list 037)"}, // code_na037Code
  {"unknown", "unknown (NA list 038)"}, // code_na038Code
  {"unknown", "unknown (NA list 039)"}, // code_na039Code
  {"unknown", "unknown (NA list 040)"}, // code_na040Code
  {"unknown", "unknown (NA list 041)"}, // code_na041Code
  {"unknown", "unknown (NA list 042)"}, // code_na042Code
  {"unknown", "unknown (NA list 043)"}, // code_na043Code
  {"unknown", "unknown (NA list 044)"}, // code_na044Code
  {"unknown", "unknown (NA list 045)"}, // code_na045Code
  {"unknown", "unknown (NA list 046)"}, // code_na046Code
  {"unknown", "unknown (NA list 047)"}, // code_na047Code
  {"unknown", "unknown (NA list 048)"}, // code_na048Code
  {"unknown", "unknown (NA list 049)"}, // code_na049Code
  {"unknown", "unknown (NA list 050)"}, // code_na050Code
  {"unknown", "unknown (NA list 051)"}, // code_na051Code
  {"unknown", "unknown (NA list 052)"}, // code_na052Code
  {"unknown", "unknown (NA list 053)"}, // code_na053Code
  {"unknown", "unknown (NA list 054)"}, // code_na054Code
  {"unknown", "unknown (NA list 055)"}, // code_na055Code
  {"unknown", "unknown (NA list 056)"}, // code_na056Code
  {"unknown", "unknown (NA list 057)"}, // code_na057Code
  {"unknown", "unknown (NA list 058)"}, // code_na058Code
  {"unknown", "unknown (NA list 059)"}, // code_na059Code
  {"unknown", "unknown (NA list 060)"}, // code_na060Code
  {"unknown", "unknown (NA list 061)"}, // code_na061Code
  {"unknown", "unknown (NA list 062)"}, // code_na062Code
  {"unknown", "unknown (NA list 063)"}, // code_na063Code
  {"unknown", "unknown (NA list 064)"}, // code_na064Code
  {"unknown", "unknown (NA list 065)"}, // code_na065Code
  {"unknown", "unknown (NA list 066)"}, // code_na066Code
  {"unknown", "unknown (NA list 067)"}, // code_na067Code
  {"unknown", "unknown (NA list 068)"}, // code_na068Code
  {"unknown", "unknown (NA list 069)"}, // code_na069Code
  {"unknown", "unknown (NA list 070)"}, // code_na070Code
  {"unknown", "unknown (NA list 071)"}, // code_na071Code
  {"unknown", "unknown (NA list 072)"}, // code_na072Code
  {"unknown", "unknown (NA list 073)"}, // code_na073Code
  {"unknown", "unknown (NA list 074)"}, // code_na074Code
  {"unknown", "unknown (NA list 075)"}, // code_na075Code
  {"unknown", "unknown (NA list 076)"}, // code_na076Code
  {"unknown", "unknown (NA list 077)"}, // code_na077Code
  {"unknown", "unknown (NA list 078)"}, // code_na078Code
  {"unknown", "unknown (NA list 079)"}, // code_na079Code
  {"unknown", "unknown (NA list 080)"}, // code_na080Code
  {"unknown", "unknown (NA list 081)"}, // code_na081Code
  {"unknown", "unknown (NA list 082)"}, // code_na082Code
  {"unknown", "unknown (NA list 083)"}, // code_na083Code
  {"unknown", "unknown (NA list 084)"}, // code_na084Code
  {"unknown", "unknown (NA list 085)"}, // code_na085Code
  {"unknown", "unknown (NA list 086)"}, // code_na086Code
  {"unknown", "unknown (NA list 087)"}, // code_na087Code
  {"unknown", "unknown (NA list 088)"}, // code_na088Code
  {"unknown", "unknown (NA list 089)"}, // code_na089Code
  {"unknown", "unknown (NA list 090)"}, // code_na090Code
  {"unknown", "unknown (NA list 091)"}, // code_na091Code
  {"unknown", "unknown (NA list 092)"}, // code_na092Code
  {"unknown", "unknown (NA list 093)"}, // code_na093Code
  {"unknown", "unknown (NA list 094)"}, // code_na094Code
  {"unknown", "unknown (NA list 095)"}, // code_na095Code
  {"unknown", "unknown (NA list 096)"}, // code_na096Code
  {"unknown", "unknown (NA list 097)"}, // code_na097Code
  {"unknown", "unknown (NA list 098)"}, // code_na098Code
  {"unknown", "unknown (NA list 099)"}, // code_na099Code
  {"unknown", "unknown (NA list 100)"}, // code_na100Code
  {"unknown", "unknown (NA list 101)"}, // code_na101Code
  {"unknown", "unknown (NA list 102)"}, // code_na102Code
  {"unknown", "unknown (NA list 103)"}, // code_na103Code
  {"unknown", "unknown (NA list 104)"}, // code_na104Code
  {"unknown", "unknown (NA list 105)"}, // code_na105Code
  {"unknown", "unknown (NA list 106)"}, // code_na106Code
  {"unknown", "unknown (NA list 107)"}, // code_na107Code
  {"unknown", "unknown (NA list 108)"}, // code_na108Code
  {"unknown", "unknown (NA list 109)"}, // code_na109Code
  {"unknown", "unknown (NA list 110)"}, // code_na110Code
  {"unknown", "unknown (NA list 111)"}, // code_na111Code
  {"unknown", "unknown (NA list 112)"}, // code_na112Code
  {"unknown", "unknown (NA list 113)"}, // code_na113Code
  {"unknown", "unknown (NA list 114)"}, // code_na114Code
  {"unknown", "unknown (NA list 115)"}, // code_na115Code
  {"unknown", "unknown (NA list 116)"}, // code_na116Code
  {"unknown", "unknown (NA list 117)"}, // code_na117Code
  {"unknown", "unknown (NA list 118)"}, // code_na118Code
  {"unknown", "unknown (NA list 119)"}, // code_na119Code
  {"unknown", "unknown (NA list 120)"}, // code_na120Code
  {"unknown", "unknown (NA list 121)"}, // code_na121Code
  {"unknown", "unknown (NA list 122)"}, // code_na122Code
  {"unknown", "unknown (NA list 123)"}, // code_na123Code
  {"unknown", "unknown (NA list 124)"}, // code_na124Code
  {"unknown", "unknown (NA list 125)"}, // code_na125Code
  {"unknown", "unknown (NA list 126)"}, // code_na126Code
  {"unknown", "unknown (NA list 127)"}, // code_na127Code
  {"unknown", "unknown (NA list 128)"}, // code_na128Code
  {"unknown", "unknown (NA list 129)"}, // code_na129Code
  {"unknown", "unknown (NA list 130)"}, // code_na130Code
  {"unknown", "unknown (NA list 131)"}, // code_na131Code
  {"unknown", "unknown (NA list 132)"}, // code_na132Code
  {"unknown", "unknown (NA list 133)"}, // code_na133Code
  {"unknown", "unknown (NA list 134)"}, // code_na134Code
  {"unknown", "unknown (NA list 135)"}, // code_na135Code
  {"unknown", "unknown (NA list 136)"}, // code_na136Code
  {"unknown", "unknown (EU list 000)"}, // code_eu000Code
  {"unknown", "unknown (EU list 001)"}, // code_eu001Code
  {"unknown", "unknown (EU list 002)"}, // code_eu002Code
  {"unknown", "unknown (EU list 004)"}, // code_eu004Code
  {"unknown", "unknown (EU list 005)"}, // code_eu005Code
  {"unknown", "unknown (EU list 006)"}, // code_eu006Code
  {"unknown", "unknown (EU list 007)"}, // code_eu007Code
  {"unknown", "unknown (EU list 008)"}, // code_eu008Code
  {"unknown", "unknown (EU list 011)"}, // code_eu011Code
  {"unknown", "unknown (EU list 012)"}, // code_eu012Code
  {"unknown", "unknown (EU list 013)"}, // code_eu013Code
  {"unknown", "unknown (EU list 015)"}, // code_eu015Code
  {"unknown", "unknown (EU list 016)"}, // code_eu016Code
  {"unknown", "unknown (EU list 017)"}, // code_eu017Code
  {"unknown", "unknown (EU list 018)"}, // code_eu018Code
  {"unknown", "unknown (EU list 019)"}, // code_eu019Code
  {"unknown", "unknown (EU list 020)"}, // code_eu020Code
  {"unknown", "unknown (EU list 021)"}, // code_eu021Code
  {"unknown", "unknown (EU list 022)"}, // code_eu022Code
  {"unknown", "unknown (EU list 024)"}, // code_eu024Code
  {"unknown", "unknown (EU list 025)"}, // code_eu025Code
  {"unknown", "unknown (EU list 026)"}, // code_eu026Code
  {"unknown", "unknown (EU list 027)"}, // code_eu027Code
  {"unknown", "unknown (EU list 028)"}, // code_eu028Code
  {"unknown", "unknown (EU list 029)"}, // code_eu029Code
  {"unknown", "unknown (EU list 030)"}, // code_eu030Code
  {"unknown", "unknown (EU list 031)"}, // code_eu031Code
  {"unknown", "unknown (EU list 032)"}, // code_eu032Code
  {"unknown", "unknown (EU list 033)"}, // code_eu033Code
  {"unknown", "unknown (EU list 034)"}, // code_eu034Code
  {"unknown", "unknown (EU list 036)"}, // code_eu036Code
  {"unknown", "unknown (EU list 037)"}, // code_eu037Code
  {"unknown", "unknown (EU list 038)"}, // code_eu038Code
  {"unknown", "unknown (EU list 039)"}, // code_eu039Code
  {"unknown", "unknown (EU list 040)"}, // code_eu040Code
  {"unknown", "unknown (EU list 041)"}, // code_eu041Code
  {"unknown", "unknown (EU list 042)"}, // code_eu042Code
  {"unknown", "unknown (EU list 043)"}, // code_eu043Code
  {"unknown", "unknown (EU list 044)"}, // code_eu044Code
  {"unknown", "unknown (EU list 045)"}, // code_eu045Code
  {"unknown", "unknown (EU list 046)"}, // code_eu046Code
  {"unknown", "unknown (EU list 047)"}, // code_eu047Code
  {"unknown", "unknown (EU list 048)"}, // code_eu048Code
  {"unknown", "unknown (EU list 049)"}, // code_eu049Code
  {"unknown", "unknown (EU list 050)"}, // code_eu050Code
  {"unknown", "unknown (EU list 051)"}, // code_eu051Code
  {"unknown", "unknown (EU list 052)"}, // code_eu052Code
  {"unknown", "unknown (EU list 053)"}, // code_eu053Code
  {"unknown", "unknown (EU list 054)"}, // code_eu054Code
  {"unknown", "unknown (EU list 055)"}, // code_eu055Code
  {"unknown", "unknown (EU list 056)"}, // code_eu056Code
  {"unknown", "unknown (EU list 058)"}, // code_eu058Code
  {"unknown", "unknown (EU list 059)"}, // code_eu059Code
  {"unknown", "unknown (EU list 060)"}, // code_eu060Code
  {"unknown", "unknown (EU list 061)"}, // code_eu061Code
  {"unknown", "unknown (EU list 062)"}, // code_eu062Code
  {"unknown", "unknown (EU list 063)"}, // code_eu063Code
  {"unknown", "unknown (EU list 064)"}, // code_eu064Code
  {"unknown", "unknown (EU list 065)"}, // code_eu065Code
  {"unknown", "unknown (EU list 066)"}, // code_eu066Code
  {"unknown", "unknown (EU list 067)"}, // code_eu067Code
  {"unknown", "unknown (EU list 068)"}, // code_eu068Code
  {"unknown", "unknown (EU list 069)"}, // code_eu069Code
  {"unknown", "unknown (EU list 070)"}, // code_eu070Code
  {"unknown", "unknown (EU list 071)"}, // code_eu071Code
  {"unknown", "unknown (EU list 072)"}, // code_eu072Code
  {"unknown", "unknown (EU list 073)"}, // code_eu073Code
  {"unknown", "unknown (EU list 074)"}, // code_eu074Code
  {"unknown", "unknown (EU list 075)"}, // code_eu075Code
  {"unknown", "unknown (EU list 076)"}, // code_eu076Code
  {"unknown", "unknown (EU list 077)"}, // code_eu077Code
  {"unknown", "unknown (EU list 078)"}, // code_eu078Code
  {"unknown", "unknown (EU list 079)"}, // code_eu079Code
  {"unknown", "unknown (EU list 080)"}, // code_eu080Code
  {"unknown", "unknown (EU list 081)"}, // code_eu081Code
  {"unknown", "unknown (EU list 082)"}, // code_eu082Code
  {"unknown", "unknown (EU list 083)"}, // code_eu083Code
  {"unknown", "unknown (EU list 084)"}, // code_eu084Code
  {"unknown", "unknown (EU list 085)"}, // code_eu085Code
  {"unknown", "unknown (EU list 086)"}, // code_eu086Code
  {"unknown", "unknown (EU list 087)"}, // code_eu087Code
  {"unknown", "unknown (EU list 088)"}, // code_eu088Code
  {"unknown", "unknown (EU list 089)"}, // code_eu089Code
  {"unknown", "unknown (EU list 090)"}, // code_eu090Code
  {"unknown", "unknown (EU list 091)"}, // code_eu091Code
  {"unknown", "unknown (EU list 092)"}, // code_eu092Code
  {"unknown", "unknown (EU list 093)"}, // code_eu093Code
  {"unknown", "unknown (EU list 094)"}, // code_eu094Code
  {"unknown", "unknown (EU list 095)"}, // code_eu095Code
  {"unknown", "unknown (EU list 096)"}, // code_eu096Code
  {"unknown", "unknown (EU list 097)"}, // code_eu097Code
  {"unknown", "unknown (EU list 098)"}, // code_eu098Code
  {"unknown", "unknown (EU list 099)"}, // code_eu099Code
  {"unknown", "unknown (EU list 100)"}, // code_eu100Code
  {"unknown", "unknown (EU list 101)"}, // code_eu101Code
  {"unknown", "unknown (EU list 102)"}, // code_eu102Code
  {"unknown", "unknown (EU list 103)"}, // code_eu103Code
  {"unknown", "unknown (EU list 104)"}, // code_eu104Code
  {"unknown", "unknown (EU list 105)"}, // code_eu105Code
  {"unknown", "unknown (EU list 106)"}, // code_eu106Code
  {"unknown", "unknown (EU list 107)"}, // code_eu107Code
  {"unknown", "unknown (EU list 108)"}, // code_eu108Code
  {"unknown", "unknown (EU list 109)"}, // code_eu109Code
  {"unknown", "unknown (EU list 110)"}, // code_eu110Code
  {"unknown", "unknown (EU list 111)"}, // code_eu111Code
  {"unknown", "unknown (EU list 112)"}, // code_eu112Code
  {"unknown", "unknown (EU list 113)"}, // code_eu113Code
  {"unknown", "unknown (EU list 114)"}, // code_eu114Code
  {"unknown", "unknown (EU list 115)"}, // code_eu115Code
  {"unknown", "unknown (EU list 116)"}, // code_eu116Code
  {"unknown", "unknown (EU list 117)"}, // code_eu117Code
  {"unknown", "unknown (EU list 118)"}, // code_eu118Code
  {"unknown", "unknown (EU list 119)"}, // code_eu119Code
  {"unknown", "unknown (EU list 120)"}, // code_eu120Code
  {"unknown", "unknown (EU list 121)"}, // code_eu121Code
  {"unknown", "unknown (EU list 122)"}, // code_eu122Code
  {"unknown", "unknown (EU list 123)"}, // code_eu123Code
  {"unknown", "unknown (EU list 124)"}, // code_eu124Code
  {"unknown", "unknown (EU list 125)"}, // code_eu125Code
  {"unknown", "unknown (EU list 126)"}, // code_eu126Code
  {"unknown", "unknown (EU list 127)"}, // code_eu127Code
  {"unknown", "unknown (EU list 128)"}, // code_eu128Code
  {"unknown", "unknown (EU list 129)"}, // code_eu129Code
  {"unknown", "unknown (EU list 130)"}, // code_eu130Code
  {"unknown", "unknown (EU list 131)"}, // code_eu131Code
  {"unknown", "unknown (EU list 132)"}, // code_eu132Code
  {"unknown", "unknown (EU list 133)"}, // code_eu133Code
  {"unknown", "unknown (EU list 134)"}, // code_eu134Code
  {"unknown", "unknown (EU list 135)"}, // code_eu135Code
  {"unknown", "unknown (EU list 136)"}, // code_eu136Code
  {"unknown", "unknown (EU list 137)"}, // code_eu137Code
  {"unknown", "unknown (EU list 138)"}, // code_eu138Code
  {"unknown", "unknown (EU list 139)"}, // code_eu139Code
  {"unknown", "unknown (EU list 140)"}, // code_eu140Code
};
static const TvbgMeta kTvbgWorldRawCodesMeta[] = {
  {"most_tvs", "unknown (universal most_tvs)"}, // code_universal_most_tvsCode
  {"panasonic", "unknown (universal panasonic)"}, // code_universal_panasonicCode
  {"ehp", "unknown (universal ehp)"}, // code_universal_ehpCode
  {"generic_fan", "unknown (universal generic_fan)"}, // code_universal_generic_fanCode
  {"projector_free", "unknown (universal projector_free)"}, // code_universal_projector_freeCode
  {"projector_on", "unknown (universal projector_on)"}, // code_universal_projector_onCode
  {"projector_off", "unknown (universal projector_off)"}, // code_universal_projector_offCode
  {"projector_menu", "unknown (universal projector_menu)"}, // code_universal_projector_menuCode
  {"roku", "unknown (universal roku)"}, // code_universal_rokuCode
  {"xiomi", "unknown (universal xiomi)"}, // code_universal_xiomiCode
  {"power_raw", "unknown (universal power_raw)"}, // code_universal_power_rawCode
  {"power_raw2", "unknown (universal power_raw2)"}, // code_universal_power_raw2Code
};

// ================= Part 4: extended raw power codes =================
// Raw mark/space timings in microseconds. Send: sendRaw(data, len, khz).
struct TvbgExtRaw { const char* brand; const char* model; const char* name; const char* source; uint16_t khz; const uint16_t* data; uint16_t len; };
static const uint16_t kTvbgExt0[] = {4497,4497,552,1683,552,1683,552,1683,552,552,552,552,552,552,552,552,552,552,552,1683,552,1683,552,1683,552,552,552,552,552,552,552,552,552,552,552,1683,552,552,552,552,552,1683,552,1683,552,552,552,552,552,1683,552,552,552,1683,552,1683,552,552,552,552,552,1683,552,1683,552,552,552};
static const uint16_t kTvbgExt1[] = {2663,860,472,860,472,444,472,444,1332,1304,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,888,444,444,888,444,444,444};
static const uint16_t kTvbgExt2[] = {8993,4497,579,552,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,552,579,552,579,552,579,1657,579,1657,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,552,579,552,579,40233,8993,2235,579};
static const uint16_t kTvbgExt3[] = {8993,4497,579,552,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,552,579,1657,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,552,579,552,579,40233,8993,2235,579};
static const uint16_t kTvbgExt4[] = {526,1578,526,1578,526,1578,526,526,526,526,526,526,526,1578,526,526,526,526,526,1578,526,526,526,526,526,526,526,526,526,526,526,526,526};
static const uint16_t kTvbgExt5[] = {868,894,868,894,1762,894,868,894,868,894,868,894,868,894,868,894,868,1788,868,894,1762,894,868};
static const uint16_t kTvbgExt6[] = {2409,602,1204,602,1204,602,1204,602,1204,602,602,602,1204,602,602,602,1204,602,602,602,602,602,602,602,602};
static const uint16_t kTvbgExt7[] = {2409,602,602,602,1204,602,1204,602,1204,602,602,602,1204,602,602,602,1204,602,602,602,602,602,602,602,602};
static const uint16_t kTvbgExt8[] = {2409,602,1204,602,602,602,1204,602,602,602,1204,602,602,602,602,602,1204,602,602,602,602,602,602,602,602};
static const uint16_t kTvbgExt9[] = {8993,4497,579,552,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,552,579,552,579,1657,579,552,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,552,579,1657,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt10[] = {8993,4497,579,552,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,552,579,1657,579,552,579,1657,579,552,579,552,579,1657,579,552,579,1657,579,552,579,1657,579,552,579,1657,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt11[] = {8993,4497,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,41337,8993,2235,579};
static const uint16_t kTvbgExt12[] = {8993,4497,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,552,579,1657,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,41337,8993,2235,579};
static const uint16_t kTvbgExt13[] = {8993,4497,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,552,579,1657,579,552,579,1657,579,552,579,552,579,552,579,1657,579,1657,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt14[] = {888,888,1776,888,888,888,888,888,888,888,888,888,888,888,888,888,888,1776,888,888,1776,888,888};
static const uint16_t kTvbgExt15[] = {270,1837,270,784,270,784,270,784,270,784,270,784,270,1837,270,1837,270,784,270,1837,270,784,270,784,270,784,270,1837,270,784,270,46474,270,1837,270,784,270,784,270,784,270,784,270,1837,270,784,270,784,270,1837,270,784,270,1837,270,1837,270,1837,270,784,270,1837,270};
static const uint16_t kTvbgExt16[] = {3493,1733,413,440,413,1320,413,440,413,440,413,440,413,440,413,440,413,440,413,440,413,440,413,440,413,440,413,440,413,1320,413,440,413,440,413,440,413,440,413,440,413,440,413,440,413,440,413,440,413,1320,413,440,413,440,413,440,413,440,413,440,413,440,413,440,413,440,413,1320,413,1320,413,1320,413,1320,413,1320,413,1320,413,440,413,440,413,1320,413,1320,413,1320,413,1320,413,1320,413,1320,413,440,413,1320,413};
static const uint16_t kTvbgExt17[] = {3493,1733,413,440,413,1320,413,440,413,440,413,440,413,440,413,440,413,440,413,440,413,440,413,440,413,440,413,440,413,1320,413,440,413,440,413,440,413,440,413,440,413,440,413,440,413,440,413,440,413,1320,413,440,413,440,413,440,413,440,413,440,413,440,413,440,413,440,413,440,413,1320,413,1320,413,1320,413,1320,413,1320,413,440,413,440,413,440,413,1320,413,1320,413,1320,413,1320,413,1320,413,440,413,1320,413};
static const uint16_t kTvbgExt18[] = {3493,1733,413,440,413,1320,413,440,413,440,413,440,413,440,413,440,413,440,413,440,413,440,413,440,413,440,413,440,413,1320,413,440,413,440,413,440,413,440,413,440,413,440,413,440,413,440,413,440,413,1320,413,440,413,440,413,440,413,440,413,440,413,440,413,440,413,440,413,1320,413,440,413,1320,413,1320,413,1320,413,1320,413,440,413,440,413,1320,413,440,413,1320,413,1320,413,1320,413,1320,413,440,413,1320,413};
static const uint16_t kTvbgExt19[] = {8993,4497,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,552,579,552,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,1657,579,1657,579,552,579,552,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,1657,579,1657,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt20[] = {8993,4497,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,1657,579,552,579,552,579,552,579,1657,579,552,579,1657,579,552,579,552,579,1657,579,1657,579,1657,579,552,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt21[] = {815,841,1657,1709,815,841,815,841,1657,841,815,841,815,841,815,1709,815,841,815,841,1657};
static const uint16_t kTvbgExt22[] = {8388,4207,500,1604,500,1604,500,500,500,500,500,500,500,500,500,500,500,500,500,500,500,1604,500,500,500,1604,500,1604,500,500,500,500,500,500,500};
static const uint16_t kTvbgExt23[] = {8388,4207,500,1604,500,1604,500,500,500,500,500,500,500,500,500,500,500,500,500,1604,500,500,500,1604,500,1604,500,1604,500,500,500,500,500,500,500};
static const uint16_t kTvbgExt24[] = {888,888,1776,888,888,888,888,888,888,888,888,888,888,1776,888,888,888,888,888,888,1776,1776,888};
static const uint16_t kTvbgExt25[] = {888,888,1776,888,888,888,888,888,888,888,888,888,888,1776,888,888,888,888,888,888,888,888,888,888,888};
static const uint16_t kTvbgExt26[] = {815,841,1657,841,815,841,815,841,815,841,815,841,815,841,815,841,815,1709,815,841,1657,841,815};
static const uint16_t kTvbgExt27[] = {868,894,868,894,1762,894,868,894,868,894,868,1788,1762,894,868,1788,868,894,1762,894,868};
static const uint16_t kTvbgExt28[] = {8993,4497,579,1657,579,552,579,552,579,552,579,552,579,1657,579,1657,579,552,579,1657,579,1657,579,552,579,552,579,552,579,1657,579,1657,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,41337,8993,2235,579};
static const uint16_t kTvbgExt29[] = {158,7442,158,4891,158,7442,158,4891,158,7442,158,4891,158,7442,158,7442,158,7442,158,4891,158,7442,158};
static const uint16_t kTvbgExt30[] = {2636,888,444,444,444,444,444,888,444,888,1332,888,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,888,444,444,444,444,444,444,444,444,888,444,444,444,444,444,444,888,888,444,444,444,444,444,444,444,444,444,444,888,444,444,888,444,444,444};
static const uint16_t kTvbgExt31[] = {8993,4523,500,2261,500,4497,500,2261,500,4497,500,2261,500,2261,500,2261,500,2261,500,2261,500,2261,500,2261,500,2261,500,2261,500,4497,500,4497,500,2261,500,33054,9019,2261,500};
static const uint16_t kTvbgExt32[] = {8993,4497,579,552,579,552,579,552,579,1657,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,552,579,552,579,1657,579,552,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt33[] = {8993,4497,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,39102,8993,2235,579};
static const uint16_t kTvbgExt34[] = {888,888,1776,888,888,888,888,888,888,888,888,1776,1776,888,888,1776,888,888,1776,888,888};
static const uint16_t kTvbgExt35[] = {8993,4497,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt36[] = {8993,4497,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt37[] = {7994,3997,500,526,500,526,500,1499,500,526,500,1499,500,526,500,526,500,526,500,3997,500,1499,500,526,500,1499,500,526,500,1499,500,526,500,526,500,526,500};
static const uint16_t kTvbgExt38[] = {8993,4497,605,500,605,1604,605,1604,605,1604,605,1604,605,500,605,500,605,500,605,1604,605,500,605,500,605,500,605,500,605,1604,605,500,605,500,605,500,605,500,605,1604,605,1604,605,1604,605,500,605,1604,605,1604,605,1604,605,1604,605,1604,605,500,605,500,605,500,605,500,605,500,605,500,605,500,605,500,605,1604,605,1604,605,1604,605,1604,605,1604,605,1604,605,1604,605,23009,8993,4497,605};
static const uint16_t kTvbgExt39[] = {8993,4497,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,43546,8993,2235,579};
static const uint16_t kTvbgExt40[] = {314,2133,314,2133,314,2133,314,909,314,909,314,909,314,2133,314,909,314,909,314,2133,314,909,314,2133,314,909,314,909,314,2133,314,909,314};
static const uint16_t kTvbgExt41[] = {314,2133,314,2133,314,2133,314,909,314,909,314,909,314,2133,314,909,314,909,314,2133,314,909,314,909,314,909,314,909,314,2133,314,909,314};
static const uint16_t kTvbgExt42[] = {314,2133,314,2133,314,2133,314,909,314,909,314,909,314,2133,314,909,314,909,314,2133,314,909,314,909,314,909,314,909,314,909,314,909,314};
static const uint16_t kTvbgExt43[] = {2998,2998,500,1499,500,1499,500,1499,500,1499,500,1499,500,1499,500,2498,500,1499,500,1499,500,1499,500,1499,500,1499,500,2498,500,1499,500,2498,500,2498,500,3892,500};
static const uint16_t kTvbgExt44[] = {452,1694,452,1694,452,1694,452,593,452,593,452,593,452,1694,452,593,452,1694,452,1694,452,593,452,1694,452,593,452,593,452,593,452,593,565};
static const uint16_t kTvbgExt45[] = {270,1837,270,784,270,784,270,784,270,1837,270,1837,270,1837,270,784,270,1837,270,784,270,784,270,1837,270,784,270,1837,270,784,270,44339,270,1837,270,784,270,784,270,784,270,1837,270,784,270,784,270,1837,270,784,270,1837,270,1837,270,784,270,1837,270,784,270,1837,270};
static const uint16_t kTvbgExt46[] = {270,1837,270,784,270,784,270,784,270,1837,270,784,270,1837,270,784,270,1837,270,784,270,784,270,1837,270,784,270,1837,270,784,270,45420,270,1837,270,784,270,784,270,784,270,1837,270,1837,270,784,270,1837,270,784,270,1837,270,1837,270,784,270,1837,270,784,270,1837,270};
static const uint16_t kTvbgExt47[] = {8993,4497,579,552,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,552,579,1657,579,1657,579,552,579,1657,579,552,579,1657,579,552,579,1657,579,552,579,552,579,1657,579,552,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt48[] = {868,894,1762,894,868,894,868,894,868,894,868,894,868,1788,868,894,868,894,868,894,1762,1788,868};
static const uint16_t kTvbgExt49[] = {868,894,1762,894,868,894,868,894,868,894,868,894,868,1788,868,894,868,894,868,894,868,894,868,894,868};
static const uint16_t kTvbgExt50[] = {8993,4497,579,552,579,552,579,552,579,552,579,1657,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt51[] = {8993,4497,579,552,579,552,579,552,579,552,579,1657,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt52[] = {517,2645,517,517,517,517,517,517,517,517,517,517,517,517,517,517,517,517,517,517,517,19910,517,2645,517,1064,1064,1064,517,517,517,517,517,517,517,517,517,517,517,517,517,65535,517,2645,517,517,517,517,517,517,517,517,517,517,517,517,517,517,517,517,517,517,517,30};
static const uint16_t kTvbgExt53[] = {8993,4497,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,552,579,1657,579,552,579,552,579,552,579,552,579,1657,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt54[] = {416,277,166,277,166,277,166,777,166,610,166,444,166,610,166,277,166,277,166,277,166,610,166,610,166,277,166,277,166,277,166,777,166,277,166};
static const uint16_t kTvbgExt55[] = {416,277,166,277,166,277,166,777,166,610,166,444,166,610,166,277,166,277,166,277,166,610,166,610,166,277,166,277,166,610,166,277,166,277,166};
static const uint16_t kTvbgExt56[] = {8993,4497,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,552,579,552,579,1657,579,1657,579,552,579,552,579,552,579,552,579,1657,579,1657,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt57[] = {8993,4497,579,552,579,552,579,1657,579,552,579,552,579,552,579,552,579,1657,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,42441,8993,2235,579};
static const uint16_t kTvbgExt58[] = {8993,4497,579,552,579,552,579,1657,579,552,579,552,579,552,579,552,579,1657,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,42441,8993,2235,579};
static const uint16_t kTvbgExt59[] = {8993,4497,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,41337,8993,2235,579};
static const uint16_t kTvbgExt60[] = {477,502,477,4090,477,5093,477,502,477,4090,477,502,477,4090,477,5093,477,502,477,4090,477,5093,477,502,477,4090,477,5093,477,5093,477,502,477,65535,477,627,326,4090,477,5093,477,627,326,4090,477,627,326,4090,477,5093,477,627,326,4090,477,5093,477,627,326,4090,477,5093,477,5093,477,502,477};
static const uint16_t kTvbgExt61[] = {868,894,868,894,1762,1788,1762,894,868,894,868,894,868,894,868,1788,868,894,1762,894,868};
static const uint16_t kTvbgExt62[] = {2409,602,602,602,1204,602,602,602,602,602,1204,602,602,602,602,602,602,602,602,602,602,602,602,602,602};
static const uint16_t kTvbgExt63[] = {8996,4511,557,557,557,557,557,557,557,557,557,557,557,557,557,1672,557,557,557,1672,557,557,557,1672,557,1672,557,1672,557,1672,557,557,557,1672,557,1672,557,1672,557,1672,557,1672,557,557,557,557,557,557,557,557,557,557,557,557,557,557,557,557,557,1672,557,1672,557,1672,557,1672,557};
static const uint16_t kTvbgExt64[] = {500,2498,500,999,999,500,500,500,500,500,500,500,500,500,500,500,500,500,500,500,500,500,500,500,500,500,500,500,500,500,500,500,500,20511,500,2498,500,999,500,500,999,500,500,999,500,500,500,500,500,500,500,500,999,999,999,999,999,500,500,999,500,65535,500,2498,500,999,999,500,500,500,500,500,500,500,500,500,500,500,500,500,500,500,500,500,500,500,500,500,500,500,500,500,500,500,500,26};
static const uint16_t kTvbgExt65[] = {8993,4497,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt66[] = {3836,3908,507,1713,507,1713,507,1713,507,1713,482,724,482,724,507,1713,482,724,507,1713,482,724,507,1713,482,724,482,724,482,724,482,724,482,724,507,1713,507,1713,482,724,507,1713,482,724,507,1713,482,724,507,1713,482};
static const uint16_t kTvbgExt67[] = {8993,4497,579,552,579,1657,579,1657,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,552,579,1657,579,552,579,1657,579,1657,579,552,579,552,579,1657,579,552,579,552,579,1657,579,552,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt68[] = {8993,4497,579,1657,579,552,579,1657,579,552,579,552,579,552,579,1657,579,552,579,552,579,1657,579,1657,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,42441,8993,2235,579};
static const uint16_t kTvbgExt69[] = {815,841,1657,841,815,841,815,841,815,841,815,841,815,841,815,841,815,841,815,841,815,841,815,841,815};
static const uint16_t kTvbgExt70[] = {8993,4497,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,46885,8993,2235,579};
static const uint16_t kTvbgExt71[] = {3998,3998,493,1004,493,1004,493,1004,493,1004,493,2008,493,2008,493,1004,493,1004,493,1004,493,2008,493,1004,493,1004,493,2008,493,2008,493,2008,493,2008,493,1004,493,1004,493,2008,493,2008,493,2008,493,1004,493,2008,493,2008,493};
static const uint16_t kTvbgExt72[] = {3998,3998,493,1004,493,1004,493,1004,493,1004,493,2008,493,2008,493,1004,493,1004,493,1004,493,2008,493,1004,493,2008,493,2008,493,2008,493,2008,493,2008,493,1004,493,1004,493,2008,493,2008,493,2008,493,1004,493,2008,493,1004,493};
static const uint16_t kTvbgExt73[] = {3998,3998,493,1004,493,1004,493,1004,493,1004,493,2008,493,2008,493,1004,493,2008,493,1004,493,2008,493,1004,493,2008,493,2008,493,2008,493,2008,493,2008,493,1004,493,1004,493,2008,493,1004,493,2008,493,1004,493,2008,493,1004,493};
static const uint16_t kTvbgExt74[] = {8993,4497,579,552,579,552,579,1657,579,552,579,552,579,1657,579,552,579,552,579,1657,579,1657,579,552,579,1657,579,1657,579,552,579,1657,579,1657,579,552,579,1657,579,1657,579,552,579,1657,579,552,579,552,579,552,579,1657,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt75[] = {8993,4497,552,1683,552,1683,552,552,552,552,552,552,552,552,552,552,552,552,552,552,552,552,552,1683,552,1683,552,1683,552,1683,552,1683,552,1683,552,1683,552,552,552,552,552,552,552,1683,552,552,552,552,552,552,552,552,552,1683,552,1683,552,1683,552,552,552,1683,552,1683,552,1683,552};
static const uint16_t kTvbgExt76[] = {8993,4497,579,552,579,1657,579,1657,579,552,579,552,579,552,579,552,579,1657,579,1657,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,552,579,552,579,1657,579,552,579,1657,579,552,579,552,579,552,579,1657,579,1657,579,552,579,1657,579,552,579,1657,579,43546,8993,2235,579};
static const uint16_t kTvbgExt77[] = {8993,4497,579,552,579,1657,579,1657,579,552,579,552,579,552,579,552,579,1657,579,1657,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,552,579,1657,579,552,579,1657,579,552,579,1657,579,552,579,1657,579,1657,579,552,579,1657,579,552,579,1657,579,43546,8993,2235,579};
static const uint16_t kTvbgExt78[] = {8993,4497,579,552,579,552,579,552,579,1657,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt79[] = {8993,4497,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,1657,579,1657,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,552,579,552,579,1657,579,1657,579,552,579,1657,579,41337,8993,2235,579};
static const uint16_t kTvbgExt80[] = {8993,4497,579,552,579,552,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,1657,579,1657,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,552,579,1657,579,552,579,552,579,1657,579,552,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt81[] = {471,2031,471,2031,471,4562,471,4562,471,2031,471,2031,471,2031,471,4562,471,4562,471,4562,471,2031,471,4562,471};
static const uint16_t kTvbgExt82[] = {471,2031,471,2031,471,4562,471,4562,471,2031,471,2031,471,2031,471,4562,471,4562,471,2031,471,2031,471,2031,471};
static const uint16_t kTvbgExt83[] = {8993,4497,579,1657,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,552,579,1657,579,552,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,552,579,1657,579,552,579,1657,579,552,579,1657,579,552,579,552,579,1657,579,552,579,1657,579,552,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt84[] = {8967,4523,552,579,552,579,552,579,552,1709,552,579,552,579,552,579,552,579,552,1709,552,1709,552,1709,552,1709,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,1709,552,1709,552,1709,552,1709,552};
static const uint16_t kTvbgExt85[] = {3927,3999,500,1000,500,1999,500,1000,500,1000,500,1000,500,1000,500,1999,500,1999,500,1999,500,1000,500,1999,500,1999,500,1999,500,1000,500,1999,500,1999,500,1999,500,1999,500,1000,500,1000,500,1000,500,1999,500,1000,500,1000,500};
static const uint16_t kTvbgExt86[] = {3927,3999,500,1000,500,1999,500,1000,500,1000,500,1000,500,1000,500,1999,500,1999,500,1999,500,1000,500,1999,500,1000,500,1999,500,1000,500,1999,500,1999,500,1999,500,1999,500,1000,500,1000,500,1000,500,1999,500,1000,500,1999,500};
static const uint16_t kTvbgExt87[] = {3927,3999,500,1000,500,1999,500,1000,500,1000,500,1000,500,1000,500,1999,500,1000,500,1999,500,1000,500,1999,500,1000,500,1999,500,1000,500,1999,500,1999,500,1999,500,1999,500,1000,500,1999,500,1000,500,1999,500,1000,500,1999,500};
static const uint16_t kTvbgExt88[] = {8993,4497,579,552,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,552,579,552,579,1657,579,1657,579,1657,579,552,579,1657,579,552,579,1657,579,1657,579,552,579,552,579,552,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt89[] = {8993,4497,579,552,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,552,579,552,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt90[] = {8480,4240,552,502,552,1581,552,502,552,1581,552,502,552,1581,552,502,552,1581,552,1581,552,502,552,1581,552,502,552,1581,552,502,552,1581,552,502,552,502,552,502,552,1581,552,1581,552,1581,552,502,552,502,552,502,552,1581,552,1581,552,502,552,502,552,502,552,1581,552,1581,552,1581,552};
static const uint16_t kTvbgExt91[] = {3471,1736,421,421,421,1288,421,421,421,421,421,421,421,421,421,421,421,421,421,421,421,421,421,421,421,421,421,421,421,1288,421,421,421,421,421,421,421,421,421,421,421,421,421,421,421,421,421,421,421,1288,421,421,421,421,421,421,421,421,421,421,421,421,421,421,421,421,421,1288,421,421,421,1288,421,1288,421,1288,421,1288,421,421,421,421,421,1288,421,421,421,1288,421,1288,421,1288,421,1288,421,421,421,1288,421};
static const uint16_t kTvbgExt92[] = {8993,4497,552,552,552,552,552,552,552,552,552,552,552,552,552,552,552,1683,552,1683,552,1683,552,552,552,552,552,552,552,1683,552,1683,552,552,552,1683,552,1683,552,1683,552,1683,552,552,552,552,552,552,552,552,552,552,552,552,552,552,552,552,552,1683,552,1683,552,1683,552,1683,552};
static const uint16_t kTvbgExt93[] = {8993,4497,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,552,579,1657,579,552,579,552,579,552,579,552,579,1657,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt94[] = {8993,4497,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt95[] = {8993,4497,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt96[] = {8993,4497,579,552,579,1657,579,552,579,552,579,552,579,552,579,1657,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt97[] = {8993,4497,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,552,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt98[] = {888,888,1776,888,888,888,888,888,888,888,888,888,888,1776,1776,888,888,888,888,888,888,888,888};
static const uint16_t kTvbgExt99[] = {8480,4240,552,502,552,1581,552,502,552,1581,552,502,552,1581,552,502,552,1581,552,1581,552,502,552,1581,552,502,552,1581,552,502,552,1581,552,502,552,1581,552,1581,552,502,552,1581,552,1581,552,502,552,502,552,502,552,502,552,502,552,1581,552,502,552,502,552,1581,552,1581,552,1581,552};
static const uint16_t kTvbgExt100[] = {8480,4240,552,502,552,1581,552,502,552,1581,552,502,552,1581,552,502,552,1581,552,1581,552,502,552,1581,552,502,552,1581,552,502,552,1581,552,502,552,502,552,1581,552,502,552,1581,552,1581,552,502,552,502,552,502,552,1581,552,502,552,1581,552,502,552,502,552,1581,552,1581,552,1581,552};
static const uint16_t kTvbgExt101[] = {3927,3999,500,1999,500,1999,500,1999,500,1999,500,1000,500,1000,500,1999,500,1999,500,1999,500,1000,500,1999,500,1999,500,1000,500,1000,500,1000,500,1000,500,1999,500,1999,500,1000,500,1000,500,1000,500,1999,500,1000,500,1000,500};
static const uint16_t kTvbgExt102[] = {3927,3999,500,1999,500,1999,500,1999,500,1999,500,1000,500,1000,500,1999,500,1999,500,1999,500,1000,500,1999,500,1000,500,1000,500,1000,500,1000,500,1000,500,1999,500,1999,500,1000,500,1000,500,1000,500,1999,500,1000,500,1999,500};
static const uint16_t kTvbgExt103[] = {3927,3999,500,1999,500,1999,500,1999,500,1999,500,1000,500,1000,500,1999,500,1000,500,1999,500,1000,500,1999,500,1000,500,1000,500,1000,500,1000,500,1000,500,1999,500,1999,500,1000,500,1999,500,1000,500,1999,500,1000,500,1999,500};
static const uint16_t kTvbgExt104[] = {3471,1736,421,421,421,1288,421,421,421,421,421,421,421,421,421,421,421,421,421,421,421,421,421,421,421,421,421,421,421,1288,421,421,421,421,421,421,421,421,421,421,421,421,421,421,421,421,421,421,421,1288,421,421,421,421,421,421,421,421,421,421,421,421,421,421,421,421,421,1288,421,1288,421,1288,421,1288,421,1288,421,1288,421,421,421,421,421,1288,421,1288,421,1288,421,1288,421,1288,421,1288,421,421,421,1288,421};
static const uint16_t kTvbgExt105[] = {3471,1736,421,421,421,1288,421,421,421,421,421,421,421,421,421,421,421,421,421,421,421,421,421,421,421,421,421,421,421,1288,421,421,421,421,421,421,421,421,421,421,421,421,421,421,421,421,421,421,421,1288,421,421,421,421,421,421,421,421,421,421,421,421,421,421,421,421,421,421,421,1288,421,1288,421,1288,421,1288,421,1288,421,421,421,421,421,421,421,1288,421,1288,421,1288,421,1288,421,1288,421,421,421,1288,421};
static const uint16_t kTvbgExt106[] = {8993,4497,579,1657,579,1657,579,552,579,552,579,1657,579,1657,579,552,579,552,579,552,579,552,579,1657,579,1657,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,40233,8993,2235,579};
static const uint16_t kTvbgExt107[] = {868,894,868,894,1762,894,868,894,868,894,868,894,868,1788,868,894,868,894,1762,894,868,894,868};
static const uint16_t kTvbgExt108[] = {250,1803,250,805,250,805,250,805,250,805,250,805,250,1803,250,1803,250,805,250,1803,250,805,250,805,250,805,250,1803,250,805,250,44001,250,1803,250,805,250,805,250,805,250,805,250,1803,250,805,250,805,250,1803,250,805,250,1803,250,1803,250,1803,250,805,250,1803,250};
static const uint16_t kTvbgExt109[] = {8993,4497,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,552,579,1657,579,552,579,552,579,1657,579,552,579,1657,579,552,579,1657,579,552,579,1657,579,1657,579,552,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt110[] = {2663,860,472,860,472,444,472,444,1332,1304,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,888};
static const uint16_t kTvbgExt111[] = {3513,3594,892,2648,892,2648,892,2648,892,2648,892,2648,892,2648,892,2648,892,838,892,838,892,838,892,838,892,838,892,838,892,838,892,838,892,838,892,838,892,838,892,838,892,2648,892,2648,892,2648,892,2648,892,2648,892};
static const uint16_t kTvbgExt112[] = {8993,4497,579,552,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt113[] = {8993,4497,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,1657,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt114[] = {8993,4497,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,552,579,1657,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,552,579,552,579,40233,8993,2235,579};
static const uint16_t kTvbgExt115[] = {3513,3594,892,2648,892,838,892,838,892,2648,892,838,892,2648,892,838,892,838,892,838,892,838,892,838,892,2648,892,838,892,2648,892,2648,892,838,892,2648,892,838,892,2648,892,2648,892,2648,892,2648,892,2648,892,838,892};
static const uint16_t kTvbgExt116[] = {394,605,394,1210,394,2787,394,1709,394,2288,394,1709,394,2288,394,1709,394,2288,394,1709,394,2288,394,605,394,1210,394,1709,394,2288,394,605,394,1210,394,605,394,1210,394,605,394,1210,394,1709,394,2288,394};
static const uint16_t kTvbgExt117[] = {8993,4497,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,552,579,1657,579,1657,579,552,579,552,579,552,579,552,579,1657,579,1657,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt118[] = {8388,4207,500,1604,500,1604,500,500,500,500,500,500,500,500,500,1604,500,500,500,500,500,1604,500,500,500,1604,500,1604,500,500,500,500,500,500,500};
static const uint16_t kTvbgExt119[] = {8388,4207,500,1604,500,1604,500,500,500,500,500,500,500,500,500,1604,500,500,500,1604,500,500,500,1604,500,1604,500,1604,500,500,500,500,500,500,500};
static const uint16_t kTvbgExt120[] = {8388,4207,500,1604,500,1604,500,500,500,500,500,500,500,500,500,1604,500,500,500,1604,500,1604,500,500,500,1604,500,500,500,500,500,500,500,500,500};
static const uint16_t kTvbgExt121[] = {8993,4497,579,552,579,552,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,1657,579,1657,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,552,579,1657,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,1657,579,552,579,42441,8993,2235,579};
static const uint16_t kTvbgExt122[] = {8993,4497,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,552,579,1657,579,552,579,552,579,1657,579,552,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,42441,8993,2235,579};
static const uint16_t kTvbgExt123[] = {471,2031,471,2031,471,4562,471,4562,471,2031,471,2031,471,2031,471,2031,471,2031,471,2031,471,2031,471,2031,471};
static const uint16_t kTvbgExt124[] = {4996,1998,999,999,999,2998,999,2998,999,999,999,999,999,999,999,999,999,999,999,999,999,2998,999,999,999,2998,999};
static const uint16_t kTvbgExt125[] = {8993,4497,579,552,579,552,579,552,579,552,579,1657,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt126[] = {138,7398,138,7398,138,7398,138,7398,138,7398,138,4950,138,7398,138,7398,138,7398,138,4950,138,7398,138};
static const uint16_t kTvbgExt127[] = {8993,4497,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,1657,579,1657,579,552,579,1657,579,552,579,552,579,552,579,1657,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,41337,8993,2235,579};
static const uint16_t kTvbgExt128[] = {8993,4497,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,41337,8993,2235,579};
static const uint16_t kTvbgExt129[] = {8996,4511,557,1672,557,1672,557,1672,557,557,557,1672,557,1672,557,1672,557,557,557,557,557,557,557,557,557,1672,557,557,557,557,557,557,557,1672,557,557,557,557,557,557,557,557,557,557,557,557,557,557,557,1672,557,1672,557,1672,557,1672,557,1672,557,1672,557,1672,557,1672,557,557,557};
static const uint16_t kTvbgExt130[] = {512,2590,512,512,512,512,512,512,512,512,512,512,512,512,512,512,512,512,512,512,512,19585,512,2590,512,1053,1053,1053,512,512,512,512,512,512,512,512,512,512,512,512,512,65535,512,2590,512,512,512,512,512,512,512,512,512,512,512,512,512,512,512,512,512,512,512,28};
static const uint16_t kTvbgExt131[] = {8993,4497,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,41337,8993,2235,579};
static const uint16_t kTvbgExt132[] = {841,2340,394,999,394,999,394,1683,394,999,394,1683,394,999,394,1683,394,999,394,999,394,1683,394,999,394,1683,394,999,394,1683,394,1683,394,999,394,1683,394,999,394,1683,394};
static const uint16_t kTvbgExt133[] = {8993,4497,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,1657,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,42441,8993,2235,579};
static const uint16_t kTvbgExt134[] = {8993,4497,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,552,579,1657,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,552,579,40233,8993,2235,579};
static const uint16_t kTvbgExt135[] = {8993,4497,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,552,579,552,579,552,579,552,579,1657,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,41337,8993,2235,579};
static const uint16_t kTvbgExt136[] = {511,5140,511,5140,511,537,511,4117,511,5140,511,537,511,4117,511,5140,511,537,511,4117,511,537,511,4117,511,5140,511,537,511,4117,511,5140,511,537,511,4117,511,5140,511,5140,511,537,511};
static const uint16_t kTvbgExt137[] = {511,5140,511,5140,511,537,511,4117,511,5140,511,537,511,4117,511,5140,511,537,511,4117,511,537,511,4117,511,5140,511,5140,511,537,511,4117,511,537,511,4117,511,5140,511,5140,511,537,511};
static const uint16_t kTvbgExt138[] = {868,894,868,894,1762,894,868,894,868,894,868,894,868,894,868,894,868,894,868,894,868,894,868,894,868};
static const uint16_t kTvbgExt139[] = {3471,1736,421,421,421,1288,421,421,421,1288,421,421,421,1288,421,421,421,1288,421,421,421,1288,421,421,421,1288,421,1288,421,421,421,1288,421,421,421,1288,421,1288,421,1288,421,1288,421,421,421,421,421,421,421,1288,421,421,421,1288,421,421,421,421,421,1288,421,421,421,421,421,421,421,421,421,1288,421,1288,421,421,421,1288,421,421,421,421,421,421,421,1288,421,421,421,421,421,421,421,1288,421,421,421,1288,421,1288,421};
static const uint16_t kTvbgExt140[] = {8993,4497,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,1657,579,552,579,1657,579,1657,579,552,579,552,579,1657,579,552,579,552,579,1657,579,552,579,552,579,40233,8993,2235,579};
static const uint16_t kTvbgExt141[] = {8993,4497,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,39102,8993,2235,579};
static const uint16_t kTvbgExt142[] = {868,894,868,894,1762,894,868,894,868,894,868,894,868,1788,1762,894,868,894,868,894,868,894,868};
static const uint16_t kTvbgExt143[] = {4497,4497,552,552,552,552,552,552,552,1683,552,1683,552,552,552,552,552,552,552,552,552,552,552,552,552,1683,552,1683,552,552,552,552,552,552,552,1683,552,1683,552,552,552,1683,552,552,552,552,552,552,552,552,552,552,552,552,552,1683,552,552,552,1683,552,1683,552,1683,552,1683,552,48989,4497,4497,552,1683,552};
static const uint16_t kTvbgExt144[] = {8993,4497,605,1604,605,1604,605,500,605,500,605,500,605,500,605,500,605,1604,605,1604,605,500,605,500,605,500,605,1604,605,1604,605,1604,605,1604,605,500,605,1604,605,500,605,1604,605,500,605,500,605,500,605,500,605,1604,605,500,605,1604,605,500,605,1604,605,1604,605,1604,605,1604,605};
static const uint16_t kTvbgExt145[] = {250,1803,250,805,250,805,250,805,250,805,250,1803,250,1803,250,805,250,1803,250,805,250,805,250,805,250,805,250,1803,250,805,250,44001,250,1803,250,805,250,805,250,805,250,805,250,805,250,805,250,1803,250,805,250,1803,250,1803,250,1803,250,1803,250,805,250,1803,250};
static const uint16_t kTvbgExt146[] = {250,1803,250,805,250,805,250,805,250,805,250,805,250,1803,250,805,250,1803,250,805,250,805,250,805,250,805,250,1803,250,805,250,45000,250,1803,250,805,250,805,250,805,250,805,250,1803,250,805,250,1803,250,805,250,1803,250,1803,250,1803,250,1803,250,805,250,1803,250};
static const uint16_t kTvbgExt147[] = {8993,4497,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,552,579,552,579,1657,579,1657,579,552,579,552,579,552,579,552,579,1657,579,1657,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,41337,8993,2235,579};
static const uint16_t kTvbgExt148[] = {8993,4497,579,552,579,552,579,1657,579,1657,579,552,579,552,579,1657,579,552,579,1657,579,552,579,1657,579,552,579,552,579,1657,579,1657,579,552,579,552,579,1657,579,552,579,1657,579,552,579,552,579,552,579,552,579,1657,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,41337,8993,2235,579};
static const uint16_t kTvbgExt149[] = {8020,3997,500,500,500,500,500,1499,500,500,500,1499,500,1499,500,1499,500,1499,500,4023,500,1499,500,1499,500,500,500,500,500,500,500,500,500,500,500,500,500};
static const uint16_t kTvbgExt150[] = {8993,4497,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,1657,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt151[] = {8993,4497,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,1657,579,1657,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,41337,8993,2235,579};
static const uint16_t kTvbgExt152[] = {815,841,1657,841,815,841,815,841,815,841,815,1709,1657,841,815,1709,815,841,1657,841,815};
static const uint16_t kTvbgExt153[] = {250,1803,250,805,250,805,250,805,250,1803,250,1803,250,1803,250,805,250,1803,250,805,250,805,250,1803,250,805,250,1803,250,805,250,42003,250,1803,250,805,250,805,250,805,250,1803,250,805,250,805,250,1803,250,805,250,1803,250,1803,250,805,250,1803,250,805,250,1803,250};
static const uint16_t kTvbgExt154[] = {250,1803,250,805,250,805,250,805,250,1803,250,805,250,1803,250,805,250,1803,250,805,250,805,250,1803,250,805,250,1803,250,805,250,43002,250,1803,250,805,250,805,250,805,250,1803,250,1803,250,805,250,1803,250,805,250,1803,250,1803,250,805,250,1803,250,805,250,1803,250};
static const uint16_t kTvbgExt155[] = {8993,4497,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,552,579,552,579,1657,579,552,579,552,579,1657,579,1657,579,552,579,552,579,552,579,552,579,1657,579,1657,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,41337,8993,2235,579};
static const uint16_t kTvbgExt156[] = {471,2031,471,2031,471,4562,471,4562,471,2031,471,2031,471,2031,471,4562,471,4562,471,4562,471,2031,471,2031,471};
static const uint16_t kTvbgExt157[] = {8993,4497,579,552,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt158[] = {2636,888,444,444,444,444,444,888,444,888,1332,888,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,888,444,444,888,888,888,888,444,444,888,444,444,888,888,444,444,888,888,444,444,444,444,444,444,444,444,888,444,444,888,444,444,444};
static const uint16_t kTvbgExt159[] = {4497,4497,552,552,552,1683,552,1683,552,1683,552,552,552,552,552,552,552,552,552,552,552,1683,552,1683,552,1683,552,552,552,552,552,552,552,552,552,1683,552,1683,552,552,552,1683,552,552,552,552,552,552,552,552,552,552,552,552,552,1683,552,552,552,1683,552,1683,552,1683,552,1683,552,48989,4497,4497,552,1683,552};
static const uint16_t kTvbgExt160[] = {8993,4497,605,1604,605,500,605,500,605,1604,605,1604,605,500,605,500,605,500,605,1604,605,500,605,500,605,500,605,500,605,500,605,1604,605,1604,605,500,605,500,605,1604,605,1604,605,1604,605,500,605,1604,605,1604,605,1604,605,1604,605,1604,605,500,605,500,605,500,605,500,605,500,605,500,605,500,605,500,605,1604,605,1604,605,1604,605,1604,605,1604,605,1604,605,1604,605,23009,8993,4497,605};
static const uint16_t kTvbgExt161[] = {8993,4497,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,41337,8993,2235,579};
static const uint16_t kTvbgExt162[] = {888,888,1776,1776,1776,888,888,888,888,1776,1776,888,888,1776,888,888,1776,888,888};
static const uint16_t kTvbgExt163[] = {8993,4497,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,45781,8993,2235,579};
static const uint16_t kTvbgExt164[] = {8993,4497,579,552,579,552,579,552,579,552,579,1657,579,552,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,552,579,1657,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,43546,8993,2235,579};
static const uint16_t kTvbgExt165[] = {841,2340,394,999,394,999,394,999,394,1683,394,1683,394,1683,394,999,394,999,394,999,394,1683,394,999,394,1683,394,999,394,1683,394,1683,394,999,394,1683,394,999,394,1683,394};
static const uint16_t kTvbgExt166[] = {2663,860,472,860,472,444,472,444,1332,1304,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,888,444,444,444,444,444,444,888,888};
static const uint16_t kTvbgExt167[] = {2636,888,444,444,444,444,444,888,444,888,1332,888,444,444,444,444,444,444,444,444,444,444,444,444,444,444,888,444,444,888,444,444,444,444,888,888,888,888,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,888,444,444,888,444,444,444};
static const uint16_t kTvbgExt168[] = {8993,4497,579,552,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,552,579,1657,579,1657,579,552,579,552,579,552,579,552,579,1657,579,1657,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt169[] = {8993,4497,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,1657,579,552,579,552,579,1657,579,552,579,1657,579,552,579,552,579,552,579,552,579,1657,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,41337,8993,2235,579};
static const uint16_t kTvbgExt170[] = {8993,4497,579,552,579,552,579,552,579,1657,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,552,579,1657,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt171[] = {227,8300,227,8300,227,8300,227,8300,227,8300,227,5488,227,8300,227,8300,227,8300,227,5488,227,8300,227};
static const uint16_t kTvbgExt172[] = {8993,4497,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,1657,579,552,579,1657,579,552,579,552,579,1657,579,552,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt173[] = {8993,4497,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,46885,8993,2235,579};
static const uint16_t kTvbgExt174[] = {8993,4497,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,1657,579,46885,8993,2235,579};
static const uint16_t kTvbgExt175[] = {868,894,868,894,1762,894,868,894,868,894,868,894,868,1788,868,894,868,894,868,894,1762,1788,868};
static const uint16_t kTvbgExt176[] = {868,894,868,894,1762,894,868,894,868,894,868,894,868,1788,868,894,868,894,868,894,868,894,868,894,868};
static const uint16_t kTvbgExt177[] = {3493,1733,413,440,413,1320,413,440,413,1320,413,440,413,1320,413,440,413,1320,413,440,413,1320,413,440,413,1320,413,1320,413,440,413,1320,413,440,413,1320,413,1320,413,1320,413,1320,413,440,413,440,413,440,413,1320,413,440,413,1320,413,440,413,440,413,1320,413,440,413,440,413,440,413,440,413,1320,413,1320,413,440,413,1320,413,440,413,440,413,440,413,1320,413,440,413,440,413,440,413,1320,413,440,413,1320,413,1320,413};
static const uint16_t kTvbgExt178[] = {8993,4497,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,1657,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt179[] = {8993,4497,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,41337,8993,2235,579};
static const uint16_t kTvbgExt180[] = {8993,4497,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,1657,579,552,579,552,579,552,579,1657,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,552,579,1657,579,1657,579,552,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt181[] = {304,2097,304,2097,304,2097,304,912,304,912,304,912,304,2097,304,912,304,912,304,2097,304,912,304,2097,304,912,304,912,304,2097,304,912,304};
static const uint16_t kTvbgExt182[] = {304,2097,304,2097,304,2097,304,912,304,912,304,912,304,2097,304,912,304,912,304,2097,304,912,304,912,304,912,304,912,304,2097,304,912,304};
static const uint16_t kTvbgExt183[] = {304,2097,304,2097,304,2097,304,912,304,912,304,912,304,2097,304,912,304,912,304,2097,304,912,304,912,304,912,304,912,304,912,304,912,304};
static const uint16_t kTvbgExt184[] = {8993,4497,579,552,579,552,579,552,579,1657,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,1657,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt185[] = {4497,4497,605,1657,605,500,605,500,605,1657,605,500,605,500,605,500,605,500,605,1657,605,500,605,500,605,1657,605,500,605,500,605,500,605,500,605,1657,605,500,605,500,605,1657,605,1657,605,500,605,500,605,1657,605,500,605,1657,605,1657,605,500,605,500,605,1657,605,1657,605,500,605};
static const uint16_t kTvbgExt186[] = {4497,4497,605,1657,605,500,605,500,605,1657,605,500,605,500,605,500,605,500,605,1657,605,500,605,500,605,1657,605,500,605,500,605,500,605,500,605,500,605,500,605,500,605,1657,605,1657,605,500,605,500,605,1657,605,1657,605,1657,605,1657,605,500,605,500,605,1657,605,1657,605,500,605};
static const uint16_t kTvbgExt187[] = {4497,4497,605,1657,605,500,605,500,605,1657,605,500,605,500,605,500,605,500,605,1657,605,500,605,500,605,1657,605,500,605,500,605,500,605,500,605,500,605,1657,605,500,605,500,605,500,605,500,605,500,605,500,605,1657,605,500,605,1657,605,1657,605,1657,605,1657,605,1657,605,1657,605};
static const uint16_t kTvbgExt188[] = {868,894,868,894,1762,894,868,894,868,894,868,894,868,894,868,1788,868,894,1762,894,868,1788,868};
static const uint16_t kTvbgExt189[] = {868,894,868,894,1762,894,868,894,868,894,868,894,868,894,868,1788,1762,1788,868,894,1762};
static const uint16_t kTvbgExt190[] = {8993,4497,579,1657,579,552,579,552,579,552,579,1657,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,552,579,1657,579,1657,579,552,579,1657,579,552,579,552,579,552,579,1657,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt191[] = {8993,4497,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,552,579,1657,579,1657,579,552,579,1657,579,552,579,552,579,1657,579,1657,579,552,579,552,579,1657,579,552,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt192[] = {8993,4497,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,1657,579,1657,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,552,579,552,579,1657,579,1657,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt193[] = {8993,4497,552,1683,552,552,552,552,552,552,552,1683,552,1683,552,1683,552,552,552,552,552,1683,552,1683,552,1683,552,552,552,552,552,552,552,1683,552,552,552,1683,552,552,552,1683,552,552,552,552,552,1683,552,552,552,1683,552,552,552,1683,552,552,552,1683,552,1683,552,552,552,1683,552};
static const uint16_t kTvbgExt194[] = {8993,4497,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt195[] = {8993,4497,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,552,579,1657,579,552,579,552,579,1657,579,552,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,41337,8993,2235,579};
static const uint16_t kTvbgExt196[] = {8993,4497,579,552,579,552,579,552,579,1657,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,552,579,552,579,1657,579,1657,579,552,579,552,579,552,579,552,579,1657,579,1657,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt197[] = {8993,4497,579,552,579,1657,579,1657,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,552,579,1657,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,39102,8993,2235,579};
static const uint16_t kTvbgExt198[] = {8993,4497,579,552,579,1657,579,1657,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,552,579,1657,579,552,579,1657,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt199[] = {8993,4497,579,552,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt200[] = {888,888,1776,888,888,888,888,888,888,888,888,888,888,1776,1776,888,888,1776,888,888,1776};
static const uint16_t kTvbgExt201[] = {8993,4497,579,552,579,552,579,552,579,1657,579,1657,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,552,579,552,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,1657,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt202[] = {8993,4497,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,552,579,1657,579,1657,579,552,579,552,579,1657,579,552,579,552,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,1657,579,1657,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,44650,8993,2235,579};
static const uint16_t kTvbgExt203[] = {8388,4260,500,579,500,1604,500,579,500,579,500,579,500,579,500,579,500,579,500,4260,500,579,500,1604,500,1604,500,1604,500,579,500,579,500,579,500,579,500};
static const uint16_t kTvbgExt204[] = {868,894,868,894,1762,894,868,894,868,894,868,894,868,1788,1762,894,868,1788,868,894,1762};
static const uint16_t kTvbgExt205[] = {8993,4497,579,1657,579,552,579,552,579,1657,579,1657,579,552,579,552,579,552,579,552,579,1657,579,1657,579,552,579,552,579,1657,579,1657,579,1657,579,552,579,1657,579,1657,579,552,579,1657,579,552,579,1657,579,552,579,1657,579,552,579,552,579,1657,579,552,579,1657,579,552,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt206[] = {8993,4497,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,552,579,552,579,552,579,1657,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,41337,8993,2235,579};
static const uint16_t kTvbgExt207[] = {8993,4497,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,552,579,1657,579,552,579,552,579,1657,579,552,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,552,579,41337,8993,2235,579};
static const uint16_t kTvbgExt208[] = {3397,3503,876,2574,876,2574,876,2574,876,2574,876,2574,876,2574,876,2574,849,876,849,876,849,876,849,876,849,876,849,876,849,876,849,876,849,876,849,876,849,876,849,876,876,2574,876,2574,876,2574,876,2574,876,2574,425};
static const uint16_t kTvbgExt209[] = {8993,4497,605,500,605,500,605,1604,605,1604,605,1604,605,500,605,500,605,500,605,1604,605,500,605,500,605,500,605,500,605,1604,605,1604,605,500,605,500,605,500,605,1604,605,1604,605,1604,605,500,605,1604,605,1604,605,1604,605,1604,605,500,605,1604,605,500,605,500,605,1604,605,500,605,500,605,500,605,1604,605,500,605,1604,605,1604,605,500,605,1604,605,1604,605,1604,605,23009,8993,4497,605};
static const uint16_t kTvbgExt210[] = {8993,4497,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt211[] = {8993,4497,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,552,579,552,579,1657,579,1657,579,1657,579,552,579,1657,579,552,579,1657,579,1657,579,552,579,552,579,552,579,1657,579,552,579,1657,579,41337,8993,2235,579};
static const uint16_t kTvbgExt212[] = {452,1694,452,1694,452,1694,452,593,452,593,452,593,452,1694,452,593,452,593,452,1694,452,593,452,593,452,593,452,593,452,593,452,593,565};
static const uint16_t kTvbgExt213[] = {8993,4497,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,552,579,1657,579,552,579,552,579,1657,579,552,579,552,579,552,579,1657,579,552,579,40233,8993,2235,579};
static const uint16_t kTvbgExt214[] = {8993,4497,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,552,579,1657,579,1657,579,552,579,1657,579,552,579,552,579,552,579,1657,579,552,579,40233,8993,2235,579};
static const uint16_t kTvbgExt215[] = {8993,4497,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,552,579,1657,579,552,579,552,579,552,579,552,579,1657,579,1657,579,552,579,1657,579,552,579,552,579,552,579,1657,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,552,579,552,579,41337,8993,2235,579};
static const uint16_t kTvbgExt216[] = {8993,4497,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,46885,8993,2235,579};
static const uint16_t kTvbgExt217[] = {394,605,394,1210,394,2787,394,1709,394,2288,394,605,394,1210,394,1709,394,2288,394,1709,394,2288,394,605,394,1210,394,1709,394,2288,394,605,394,1210,394,1709,394,2288,394,1709,394,2288,394,1709,394,2288,394};
static const uint16_t kTvbgExt218[] = {4628,4497,552,605,552,1709,552,1709,552,1709,552,605,552,605,552,605,552,605,552,605,552,1709,552,1709,552,1709,552,605,552,605,552,605,552,605,552,605,552,605,552,1709,552,605,552,1709,552,605,552,605,552,605,552,1709,552,1709,552,605,552,1709,552,605,552,1709,552,1709,552,1709,552,39996,4602,4497,631,1657,631};
static const uint16_t kTvbgExt219[] = {7994,3997,500,526,500,526,500,1499,500,526,500,1499,500,526,500,526,500,526,500,3997,500,1499,500,1499,500,1499,500,1499,500,1499,500,526,500,526,500,526,500};
static const uint16_t kTvbgExt220[] = {888,888,1776,888,888,888,888,888,888,888,888,888,888,888,888,1776,888,888,1776,888,888,1776,888};
static const uint16_t kTvbgExt221[] = {888,888,1776,888,888,888,888,888,888,888,888,888,888,888,888,1776,1776,1776,888,888,1776};
static const uint16_t kTvbgExt222[] = {2409,602,1204,602,1204,602,1204,602,1204,602,602,602,1204,602,602,602,602,602,1204,602,602,602,1204,602,1204,602,1204,602,602,602,602,602,1204,602,602,602,602,602,1204,602,602};
static const uint16_t kTvbgExt223[] = {2409,602,602,602,1204,602,1204,602,1204,602,602,602,1204,602,602,602,602,602,1204,602,602,602,1204,602,1204,602,1204,602,602,602,602,602,1204,602,602,602,602,602,1204,602,602};
static const uint16_t kTvbgExt224[] = {2409,602,1204,602,602,602,1204,602,602,602,1204,602,602,602,602,602,602,602,1204,602,602,602,1204,602,1204,602,1204,602,602,602,602,602,1204,602,602,602,602,602,1204,602,602};
static const uint16_t kTvbgExt225[] = {416,277,166,277,166,277,166,777,166,610,166,277,166,277,166,277,166,277,166,277,166,277,166,777,166,277,166};
static const uint16_t kTvbgExt226[] = {8993,4497,579,552,579,1657,579,552,579,1657,579,1657,579,552,579,552,579,1657,579,1657,579,552,579,1657,579,552,579,552,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,552,579,1657,579,552,579,1657,579,552,579,552,579,552,579,552,579,1657,579,552,579,1657,579,552,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt227[] = {8993,4497,579,552,579,552,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,1657,579,1657,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,552,579,1657,579,552,579,1657,579,552,579,552,579,552,579,552,579,1657,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt228[] = {8993,4497,579,552,579,1657,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,552,579,1657,579,552,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,46885,8993,2235,579};
static const uint16_t kTvbgExt229[] = {8993,4497,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,1657,579,1657,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,552,579,552,579,1657,579,1657,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt230[] = {8993,4497,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,552,579,1657,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt231[] = {8993,4497,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,552,579,1657,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,41337,8993,2235,579};
static const uint16_t kTvbgExt232[] = {8993,4497,605,500,605,500,605,500,605,500,605,500,605,500,605,500,605,500,605,1604,605,1604,605,500,605,1604,605,500,605,1604,605,500,605,500,605,500,605,500,605,500,605,500,605,500,605,500,605,1604,605,1604,605,1604,605,1604,605,1604,605,1604,605,1604,605,1604,605,500,605,500,605};
static const uint16_t kTvbgExt233[] = {177,4945,147,4945,147,6975,147,4945,147,4945,147,4945,147,4945,147};
static const uint16_t kTvbgExt234[] = {177,4945,147,6975,147,6975,147,4945,147,4945,147,6975,147,4945,147};
static const uint16_t kTvbgExt235[] = {8993,4497,579,552,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,552,579,1657,579,552,579,1657,579,552,579,1657,579,552,579,552,579,1657,579,552,579,1657,579,552,579,43546,8993,2235,579};
static const uint16_t kTvbgExt236[] = {8993,4497,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,41337,8993,2235,579};
static const uint16_t kTvbgExt237[] = {7994,3997,500,526,500,526,500,1499,500,526,500,526,500,1499,500,1499,500,1499,500,3997,500,1499,500,1499,500,526,500,526,500,526,500,526,500,526,500,526,500};
static const uint16_t kTvbgExt238[] = {868,894,868,894,1762,894,868,1788,868,894,1762,894,868,894,868,1788,1762,1788,868,894,868};
static const uint16_t kTvbgExt239[] = {3971,3971,500,1998,500,1998,500,1998,500,1998,500,1998,500,999,500,1998,500,1998,500,1998,500,999,500,999,500,999,500,999,500,999,500,999,500,999,500,999,500,1998,500,999,500,999,500,999,500,1998,500,1998,500,1998,500};
static const uint16_t kTvbgExt240[] = {3971,3971,500,1998,500,1998,500,1998,500,1998,500,1998,500,999,500,1998,500,1998,500,1998,500,999,500,999,500,1998,500,999,500,999,500,999,500,999,500,999,500,1998,500,999,500,999,500,999,500,1998,500,1998,500,999,500};
static const uint16_t kTvbgExt241[] = {8996,4511,557,557,557,557,557,557,557,557,557,557,557,1672,557,557,557,557,557,1672,557,1672,557,1672,557,1672,557,1672,557,1672,557,1672,557,1672,557,557,557,557,557,557,557,557,557,557,557,557,557,557,557,557,557,1672,557,1672,557,1672,557,1672,557,1672,557,1672,557,1672,557,1672,557};
static const uint16_t kTvbgExt242[] = {8993,4497,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,552,579,552,579,1657,579,552,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt243[] = {3471,1736,421,421,421,1288,421,421,421,421,421,421,421,421,421,421,421,421,421,421,421,421,421,421,421,421,421,421,421,1288,421,421,421,421,421,421,421,421,421,421,421,421,421,421,421,421,421,421,421,1288,421,421,421,421,421,421,421,421,421,421,421,1288,421,421,421,421,421,1288,421,421,421,1288,421,1288,421,1288,421,1288,421,421,421,421,421,1288,421,421,421,1288,421,1288,421,1288,421,421,421,421,421,1288,421};
static const uint16_t kTvbgExt244[] = {868,894,868,894,1762,894,868,894,868,894,868,894,868,894,868,894,868,1788,868,894,868,894,1762};
static const uint16_t kTvbgExt245[] = {3392,3392,841,841,841,2498,841,2498,841,841,841,2498,841,841,841,841,841,2498,841,841,841,2498,841,841,841,841,841,2498,841,841,841,841,841,2498,841,841,841,2498,841,2498,841,841,841,2498,841,841,841,2498,841,2498,841};
static const uint16_t kTvbgExt246[] = {2802,805,499,832,499,416,499,416,1387,1304,499,388,499,388,499,388,499,388,499,388,499,388,499,388,499,388,499,388,999,388,499,388,499,388,499,805,999};
static const uint16_t kTvbgExt247[] = {2802,805,499,832,499,416,499,416,1387,1304,499,388,499,388,499,388,499,388,499,388,499,388,499,388,499,388,499,388,499,388,499,388,999,388,499,805,499,388,499};
static const uint16_t kTvbgExt248[] = {486,5289,486,5289,486,8146,486,8146,486,8146,486,5289,486,8146,486,8146,486,8146,486,5289,486,8146,486};
static const uint16_t kTvbgExt249[] = {8993,4497,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt250[] = {8993,4497,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,42441,8993,2235,579};
static const uint16_t kTvbgExt251[] = {8993,4497,579,1657,579,552,579,1657,579,552,579,552,579,552,579,1657,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,552,579,552,579,1657,579,1657,579,552,579,552,579,552,579,552,579,40233,8993,2235,579};
static const uint16_t kTvbgExt252[] = {8993,4497,579,1657,579,552,579,1657,579,552,579,552,579,552,579,1657,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,552,579,1657,579,552,579,1657,579,552,579,552,579,1657,579,552,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt253[] = {8993,4497,579,552,579,552,579,552,579,1657,579,1657,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,552,579,552,579,1657,579,552,579,1657,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,552,579,552,579,1657,579,552,579,1657,579,552,579,552,579,552,579,1657,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt254[] = {8993,4497,579,552,579,552,579,552,579,1657,579,1657,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,1657,579,552,579,552,579,552,579,552,579,1657,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt255[] = {868,894,868,894,868,894,1762,1788,1762,1788,1762,894,868,1788,868,894,1762,894,868};
static const uint16_t kTvbgExt256[] = {868,894,868,894,868,894,1762,1788,1762,894,868,894,868,894,868,1788,868,894,1762,894,868};
static const uint16_t kTvbgExt257[] = {8993,4497,552,552,552,1683,552,552,552,1683,552,552,552,1683,552,1683,552,1683,552,1683,552,1683,552,1683,552,552,552,552,552,552,552,1683,552,1683,552,552,552,552,552,552,552,1683,552,1683,552,552,552,552,552,552,552,1683,552,1683,552,1683,552,552,552,552,552,1683,552,1683,552,1683,552,37708,8993,4497,552,552,552,1683,552,552,552,1683,552,552,552,1683,552,1683,552,1683,552,1683,552,1683,552,1683,552,552,552,552,552,552,552,1683,552,1683,552,552,552,552,552,552,552,1683,552,1683,552,552,552,552,552,1683,552,1683,552,1683,552,1683,552,552,552,552,552,1683,552,1683,552,552,552};
static const uint16_t kTvbgExt258[] = {8993,4497,552,552,552,1683,552,552,552,1683,552,552,552,1683,552,1683,552,1683,552,1683,552,1683,552,1683,552,552,552,552,552,552,552,1683,552,1683,552,552,552,1683,552,1683,552,552,552,1683,552,552,552,552,552,552,552,1683,552,552,552,552,552,1683,552,552,552,1683,552,1683,552,1683,552,37708,8993,4497,552,552,552,1683,552,552,552,1683,552,552,552,1683,552,1683,552,1683,552,1683,552,1683,552,1683,552,552,552,552,552,552,552,1683,552,1683,552,552,552,1683,552,1683,552,552,552,1683,552,552,552,552,552,1683,552,1683,552,552,552,552,552,1683,552,552,552,1683,552,1683,552,552,552};
static const uint16_t kTvbgExt259[] = {8993,4497,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,552,579,1657,579,1657,579,1657,579,552,579,552,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,1657,579,1657,579,552,579,40233,8993,2235,579};
static const uint16_t kTvbgExt260[] = {4628,4497,552,605,552,1709,552,1709,552,1709,552,605,552,605,552,605,552,605,552,605,552,1709,552,1709,552,1709,552,605,552,605,552,605,552,605,552,605,552,605,552,1709,552,1709,552,605,552,605,552,605,552,605,552,1709,552,1709,552,605,552,605,552,1709,552,1709,552,1709,552,1709,552,39996,4602,4497,631,1657,631};
static const uint16_t kTvbgExt261[] = {4497,4497,552,552,552,1683,552,1683,552,1683,552,1683,552,552,552,552,552,552,552,552,552,1683,552,1683,552,1683,552,1683,552,552,552,552,552,552,552,552,552,552,552,1683,552,1683,552,552,552,552,552,552,552,552,552,1683,552,1683,552,552,552,552,552,1683,552,1683,552,1683,552,1683,552,48989,4497,4497,552,1683,552};
static const uint16_t kTvbgExt262[] = {7994,3997,500,526,500,526,500,1499,500,526,500,1499,500,1499,500,1499,500,1499,500,3997,500,526,500,1499,500,1499,500,1499,500,526,500,526,500,1499,500,526,500};
static const uint16_t kTvbgExt263[] = {7994,3997,500,526,500,526,500,1499,500,526,500,1499,500,1499,500,1499,500,1499,500,3997,500,526,500,1499,500,526,500,526,500,1499,500,526,500,1499,500,526,500};
static const uint16_t kTvbgExt264[] = {8993,4497,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,47990,8993,2235,579};
static const uint16_t kTvbgExt265[] = {8993,4497,579,552,579,552,579,1657,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,552,579,1657,579,552,579,1657,579,1657,579,552,579,552,579,1657,579,552,579,552,579,1657,579,552,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,41337,8993,2235,579};
static const uint16_t kTvbgExt266[] = {2636,888,444,444,444,444,444,888,444,888,1332,888,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,888,888,444,444,444,444,888,444,444,888,444,444,444,444,444,444,444,444,888,888,444,444,444,444,444,444,444,444,444,444,444,444,444,444,888};
static const uint16_t kTvbgExt267[] = {2636,888,444,444,444,444,444,888,444,888,1332,888,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,888,888,444,444,444,444,888,444,444,888,444,444,444,444,444,444,444,444,888,888,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444};
static const uint16_t kTvbgExt268[] = {2636,888,444,444,444,444,444,888,444,888,1332,888,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,888,888,444,444,444,444,888,444,444,888,444,444,888,888,444,444,888,888,444,444,444,444,444,444,444,444,888,444,444,888,444,444,444};
static const uint16_t kTvbgExt269[] = {4628,4497,552,605,552,1709,552,1709,552,1709,552,605,552,605,552,605,552,605,552,605,552,1709,552,1709,552,1709,552,605,552,605,552,605,552,605,552,1709,552,1709,552,605,552,1709,552,605,552,605,552,605,552,605,552,605,552,605,552,1709,552,605,552,1709,552,1709,552,1709,552,1709,552,39996,4602,4497,631,1657,631};
static const uint16_t kTvbgExt270[] = {8993,4497,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt271[] = {8993,4497,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,552,579,1657,579,552,579,1657,579,552,579,552,579,552,579,1657,579,1657,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,39102,8993,2235,579};
static const uint16_t kTvbgExt272[] = {8993,4497,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,41337,8993,2235,579};
static const uint16_t kTvbgExt273[] = {815,841,1657,841,815,1709,1657,841,815,841,815,841,815,841,815,1709,815,841,1657,841,815};
static const uint16_t kTvbgExt274[] = {3998,3998,493,2008,493,2008,493,2008,493,2008,493,1004,493,1004,493,2008,493,2008,493,2008,493,1004,493,2008,493,2008,493,1004,493,1004,493,1004,493,1004,493,2008,493,2008,493,1004,493,1004,493,1004,493,2008,493,1004,493,1004,493};
static const uint16_t kTvbgExt275[] = {3998,3998,493,2008,493,2008,493,2008,493,2008,493,1004,493,1004,493,2008,493,2008,493,2008,493,1004,493,2008,493,1004,493,1004,493,1004,493,1004,493,1004,493,2008,493,2008,493,1004,493,1004,493,1004,493,2008,493,1004,493,2008,493};
static const uint16_t kTvbgExt276[] = {3998,3998,493,2008,493,2008,493,2008,493,2008,493,1004,493,1004,493,2008,493,1004,493,2008,493,1004,493,2008,493,1004,493,1004,493,1004,493,1004,493,1004,493,2008,493,2008,493,1004,493,2008,493,1004,493,2008,493,1004,493,2008,493};
static const uint16_t kTvbgExt277[] = {8388,4260,500,579,500,579,500,1604,500,1604,500,1604,500,579,500,1604,500,1604,500,4260,500,579,500,1604,500,579,500,579,500,579,500,579,500,579,500,579,500};
static const uint16_t kTvbgExt278[] = {8993,4497,579,1657,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt279[] = {8993,4497,579,552,579,552,579,1657,579,1657,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,1657,579,1657,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,552,579,552,579,1657,579,1657,579,1657,579,41337,8993,2235,579};
static const uint16_t kTvbgExt280[] = {3392,3392,841,841,841,2498,841,841,841,2498,841,841,841,841,841,841,841,2498,841,841,841,2498,841,841,841,841,841,2498,841,841,841,2498,841,841,841,2498,841,2498,841,2498,841,841,841,2498,841,841,841,2498,841,2498,841};
static const uint16_t kTvbgExt281[] = {4628,4497,552,1709,552,1709,552,1709,552,605,552,605,552,605,552,605,552,605,552,1709,552,1709,552,1709,552,605,552,605,552,605,552,605,552,605,552,605,552,1709,552,605,552,605,552,605,552,605,552,605,552,605,552,1709,552,605,552,1709,552,1709,552,1709,552,1709,552,1709,552,1709,552,39996,4602,4497,631,1657,631};
static const uint16_t kTvbgExt282[] = {8993,4497,579,552,579,552,579,552,579,1657,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt283[] = {951,969,634,1286,317,634,317,969,317,969,317,969,317,969,317,969,317,969,317,969,317,1603,317,317,317,969,317,969,317,1603,317,634,317,65535,951,969,634,1286,317,634,317,969,317,1603,317,317,317,969,317,969,317,969,317,969,317,1603,317,317,317,969,317,969,317,969,317,1286,317};
static const uint16_t kTvbgExt284[] = {531,1566,531,531,531,531,531,531,531,531,531,531,531,1566,531,1566,531,531,531,1566,531,531,531,531,531,531,531,1566,531,531,531,45776,531,1566,531,531,531,531,531,531,531,531,531,1566,531,531,531,531,531,1566,531,531,531,1566,531,1566,531,1566,531,531,531,1566,531};
static const uint16_t kTvbgExt285[] = {4444,4365,579,1630,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,579,1630,552,579,552,579,552,579,552,579,579,1630,552,579,552,579,579};
static const uint16_t kTvbgExt286[] = {8993,4497,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt287[] = {8993,4497,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,552,579,1657,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,42441,8993,2235,579};
static const uint16_t kTvbgExt288[] = {8993,4497,579,1657,579,552,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,552,579,552,579,552,579,1657,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,552,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt289[] = {8993,4497,605,500,605,500,605,500,605,500,605,500,605,500,605,500,605,500,605,1604,605,500,605,1604,605,1604,605,1604,605,1604,605,1604,605,1604,605,500,605,1604,605,1604,605,1604,605,500,605,500,605,500,605,500,605,1604,605,500,605,500,605,500,605,1604,605,1604,605,1604,605,1604,605};
static const uint16_t kTvbgExt290[] = {8993,4497,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,1657,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt291[] = {8993,4497,579,1657,579,1657,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,552,579,552,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt292[] = {8993,4497,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,41337,8993,2235,579};
static const uint16_t kTvbgExt293[] = {8993,4497,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,552,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,1657,579,1657,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,42441,8993,2235,579};
static const uint16_t kTvbgExt294[] = {452,1694,452,1694,452,1694,452,593,452,593,452,593,452,1694,452,593,452,1694,452,1694,452,1694,452,593,452,1694,452,593,452,593,452,1694,565};
static const uint16_t kTvbgExt295[] = {452,1694,452,1694,452,1694,452,593,452,593,452,593,452,1694,452,593,452,593,452,1694,452,593,452,1694,452,1694,452,593,452,593,452,593,565};
static const uint16_t kTvbgExt296[] = {8993,4497,605,500,605,500,605,1604,605,1604,605,1604,605,1604,605,500,605,500,605,1604,605,500,605,500,605,500,605,500,605,1604,605,1604,605,500,605,500,605,500,605,500,605,1604,605,1604,605,500,605,1604,605,1604,605,1604,605,1604,605,500,605,1604,605,500,605,500,605,1604,605,500,605,500,605,500,605,1604,605,500,605,1604,605,1604,605,500,605,1604,605,1604,605,1604,605,23009,8993,4497,605};
static const uint16_t kTvbgExt297[] = {8993,4497,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt298[] = {8993,4497,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,1657,579,552,579,552,579,1657,579,552,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,552,579,1657,579,42441,8993,2235,579};
static const uint16_t kTvbgExt299[] = {3494,3494,856,856,856,856,856,856,856,856,856,856,856,856,856,856,856,856,856,856,856,856,856,2552,856,2552,856,2552,856,2552,856,2552,856,2552,856,2552,856,2552,856,2552,856,2552,856,2552,856,856,856};
static const uint16_t kTvbgExt300[] = {8993,4497,579,552,579,552,579,552,579,1657,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt301[] = {8993,4497,579,1657,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,1657,579,42441,8993,2235,579};
static const uint16_t kTvbgExt302[] = {8993,4497,579,552,579,552,579,1657,579,1657,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,552,579,552,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,1657,579,1657,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,41337,8993,2235,579};
static const uint16_t kTvbgExt303[] = {8993,4497,579,552,579,552,579,552,579,1657,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,552,579,1657,579,552,579,552,579,552,579,552,579,1657,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt304[] = {8993,4497,579,552,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt305[] = {8993,4497,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt306[] = {8996,4511,557,557,557,1672,557,557,557,1672,557,557,557,1672,557,557,557,1672,557,1672,557,557,557,1672,557,557,557,1672,557,557,557,1672,557,557,557,1672,557,1672,557,557,557,1672,557,1672,557,557,557,557,557,557,557,557,557,557,557,1672,557,557,557,557,557,1672,557,1672,557,1672,557};
static const uint16_t kTvbgExt307[] = {8996,4511,557,557,557,1672,557,557,557,1672,557,557,557,1672,557,557,557,1672,557,1672,557,557,557,1672,557,557,557,1672,557,557,557,1672,557,557,557,557,557,1672,557,557,557,1672,557,1672,557,557,557,557,557,557,557,1672,557,557,557,1672,557,557,557,557,557,1672,557,1672,557,1672,557};
static const uint16_t kTvbgExt308[] = {8996,4511,557,557,557,1672,557,557,557,1672,557,557,557,1672,557,557,557,1672,557,1672,557,557,557,1672,557,557,557,1672,557,557,557,1672,557,557,557,557,557,557,557,1672,557,1672,557,1672,557,557,557,557,557,557,557,1672,557,1672,557,557,557,557,557,557,557,1672,557,1672,557,1672,557};
static const uint16_t kTvbgExt309[] = {471,2031,471,2031,471,4562,471,4562,471,4562,471,2031,471,2031,471,4562,471,4562,471,4562,471,2031,471,4562,471};
static const uint16_t kTvbgExt310[] = {3927,3999,500,1000,500,1999,500,1999,500,1999,500,1000,500,1000,500,1999,500,1999,500,1999,500,1000,500,1999,500,1999,500,1999,500,1000,500,1000,500,1000,500,1999,500,1999,500,1000,500,1000,500,1000,500,1999,500,1000,500,1000,500};
static const uint16_t kTvbgExt311[] = {3927,3999,500,1000,500,1999,500,1999,500,1999,500,1000,500,1000,500,1999,500,1999,500,1999,500,1000,500,1999,500,1000,500,1999,500,1000,500,1000,500,1000,500,1999,500,1999,500,1000,500,1000,500,1000,500,1999,500,1000,500,1999,500};
static const uint16_t kTvbgExt312[] = {8993,4497,579,552,579,1657,579,552,579,1657,579,552,579,1657,579,552,579,1657,579,1657,579,552,579,1657,579,552,579,1657,579,552,579,1657,579,552,579,1657,579,552,579,1657,579,552,579,552,579,552,579,1657,579,1657,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,552,579,552,579,40233,8993,2235,579};
static const uint16_t kTvbgExt313[] = {4497,4497,605,1657,605,500,605,1657,605,500,605,500,605,500,605,500,605,500,605,1657,605,500,605,1657,605,500,605,500,605,500,605,500,605,500,605,500,605,1657,605,500,605,500,605,500,605,500,605,500,605,500,605,1657,605,500,605,1657,605,1657,605,1657,605,1657,605,1657,605,1657,605};
static const uint16_t kTvbgExt314[] = {8993,4497,579,552,579,552,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,1657,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,552,579,1657,579,42441,8993,2235,579};
static const uint16_t kTvbgExt315[] = {8993,4497,579,552,579,552,579,552,579,552,579,1657,579,1657,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,552,579,552,579,1657,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt316[] = {8993,4497,579,552,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,552,579,1657,579,552,579,552,579,1657,579,1657,579,552,579,1657,579,552,579,1657,579,552,579,552,579,1657,579,552,579,1657,579,552,579,1657,579,552,579,1657,579,1657,579,552,579,1657,579,42441,8993,2235,579};
static const uint16_t kTvbgExt317[] = {552,1455,552,452,552,1455,552,452,552,1455,552,452,552,452,552,452,552,452,552,452,552};
static const uint16_t kTvbgExt318[] = {3953,3926,491,845,491,845,491,2017,491,2017,491,2017,491,2017,491,2017,491,2017,491,845,491,2017,491,845,491,2017,491,845,491,2017,491,845,491,845,491,2017,491,2017,491,845,491,845,491,2017,491,2017,491,2017,491,2017,491,2017,491,845,491,2017,491,845,491,845,491,2017,491,845,491,845,491,5698};
static const uint16_t kTvbgExt319[] = {8993,4497,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,552,579,1657,579,1657,579,552,579,552,579,552,579,1657,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,42441,8993,2235,579};
static const uint16_t kTvbgExt320[] = {8993,4497,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt321[] = {8993,4497,579,552,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,46885,8993,2235,579};
static const uint16_t kTvbgExt322[] = {3836,3908,507,1713,482,724,507,1713,482,724,507,1713,482,724,507,1713,482,724,507,1713,507,1713,482,724,507,1713,507,1713,482,724,507,1713,507,1713,482,724,482,724,507,1713,482,724,482,724,507,1713,482,724,482,724,482};
static const uint16_t kTvbgExt323[] = {512,2534,512,1025,1025,512,512,512,512,512,512,512,512,22916,512,2534,512,1025,996,1025,512,512,512,512,512,512,512,65535,512,2534,512,1025,1025,512,512,512,512,512,512,512,512,28};
static const uint16_t kTvbgExt324[] = {852,2349,413,981,413,981,413,1678,413,1678,413,1678,413,1678,413,981,413,981,413,981,413,981,413,981,413,981,413,1678,413,981,413,1678,413,981,413,1678,413,1678,413,1678,413,981,413,1678,413,981,413,1678,413};
static const uint16_t kTvbgExt325[] = {4628,4497,552,605,552,605,552,605,552,1709,552,605,552,605,552,605,552,605,552,605,552,605,552,605,552,1709,552,605,552,605,552,605,552,605,552,1709,552,1709,552,605,552,1709,552,605,552,605,552,605,552,605,552,605,552,605,552,1709,552,605,552,1709,552,1709,552,1709,552,1709,552,39996,4602,4497,631,1657,631};
static const uint16_t kTvbgExt326[] = {8993,4497,579,552,579,552,579,552,579,1657,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,552,579,44650,8993,2235,579};
static const uint16_t kTvbgExt327[] = {8993,4497,579,552,579,1657,579,552,579,552,579,1657,579,552,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,1657,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt328[] = {2663,860,472,860,472,444,472,444,1332,1304,888,888,444,444,444,444,888,444,444,888,888,444,444,888,444,444,444,444,888,444,444,444,444};
static const uint16_t kTvbgExt329[] = {8993,4497,579,552,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,1657,579,1657,579,552,579,552,579,552,579,552,579,1657,579,1657,579,552,579,1657,579,552,579,1657,579,552,579,1657,579,552,579,552,579,552,579,552,579,1657,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,41337,8993,2235,579};
static const uint16_t kTvbgExt330[] = {8993,4497,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,552,579,552,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt331[] = {8993,4497,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,552,579,552,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt332[] = {4497,4497,552,1683,552,1683,552,1683,552,552,552,552,552,552,552,552,552,552,552,1683,552,1683,552,1683,552,552,552,552,552,552,552,552,552,552,552,1683,552,1683,552,552,552,1683,552,1683,552,552,552,552,552,552,552,552,552,552,552,1683,552,552,552,552,552,1683,552,1683,552,1683,552};
static const uint16_t kTvbgExt333[] = {880,1815,880,908,880,908,880,908,880,908,880,908,1760,908,880,908,880,908,880,1815,880,908,880,908,880};
static const uint16_t kTvbgExt334[] = {815,841,1657,841,815,841,815,841,815,841,815,841,815,1709,1657,841,815,1709,815,841,1657};
static const uint16_t kTvbgExt335[] = {8993,4497,579,1657,579,1657,579,552,579,552,579,1657,579,552,579,1657,579,552,579,552,579,552,579,1657,579,1657,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt336[] = {425,2521,398,2521,398,5387,398,2521,398,2521,398,2521,398,2521,398,2521,398,5387,398,2521,398,5387,398,5387,398};
static const uint16_t kTvbgExt337[] = {425,2521,398,2521,398,5387,398,2521,398,2521,398,2521,398,2521,398,2521,398,2521,398,5387,398,5387,398,5387,398};
static const uint16_t kTvbgExt338[] = {8993,4497,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt339[] = {8993,4497,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,41337,8993,2235,579};
static const uint16_t kTvbgExt340[] = {2687,868,420,448,420,448,420,923,420,896,868,448,420,448,420,448,420,448,420,448,420,448,420,448,420,448,868,448,420,923,420,448,420,448,420,448,420,448,420,448,868,448,420,923,420,448,420};
static const uint16_t kTvbgExt341[] = {3392,1604,473,342,473,342,473,1210,473,342,473,1210,473,342,473,342,473,342,473,1210,473,1210,473,342,473,342,473,342,473,1210,473,1210,473,342,473,342,473,342,473,342,473,342,473,342,473,342,473,342,473,342,473,342,473,342,473,1210,473,342,473,342,473,342,473,342,473,1210,473,1210,473,1210,473,342,473,1210,473,342,473,342,473,342,473,1210,473,342,473,342,473,342,473,342,473,342,473,342,473,342,473,342,473};
static const uint16_t kTvbgExt342[] = {8993,4497,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,552,579,1657,579,1657,579,552,579,1657,579,552,579,552,579,1657,579,1657,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,552,579,40233,8993,2235,579};
static const uint16_t kTvbgExt343[] = {868,894,868,894,1762,1788,1762,1788,1762,894,868,894,868,1788,868,894,1762,894,868};
static const uint16_t kTvbgExt344[] = {868,894,868,894,1762,894,868,894,868,894,868,1788,1762,894,868,1788,868,894,1762,1788,868};
static const uint16_t kTvbgExt345[] = {8388,4260,500,579,500,1604,500,1604,500,579,500,1604,500,1604,500,579,500,579,500,4260,500,579,500,1604,500,1604,500,1604,500,579,500,579,500,579,500,579,500};
static const uint16_t kTvbgExt346[] = {8993,4497,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,552,579,1657,579,1657,579,552,579,552,579,552,579,552,579,1657,579,1657,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt347[] = {2409,602,1204,602,602,602,1204,602,602,602,1204,602,602,602,602,602,1204,602,1204,602,1204,602,602,602,1204,602,602,602,1204,602,602,602,602,602,602,602,602,602,602,602,602};
static const uint16_t kTvbgExt348[] = {9023,4511,557,1698,557,1698,557,557,557,1698,557,1698,557,1698,557,1698,557,557,557,557,557,557,557,557,557,557,557,557,557,557,557,557,557,1698,557,557,557,557,557,557,557,557,557,1698,557,1698,557,1698,557,1698,557,1698,557,1698,557,557,557,557,557,557,557,557,557,557,557,557,557,557,557,557,557,1698,557,1698,557,1698,557,1698,557,1698,557,1698,557,1698,557,1698,557};
static const uint16_t kTvbgExt349[] = {7994,3997,500,1499,500,1499,500,526,500,526,500,1499,500,526,500,526,500,526,500,3997,500,1499,500,526,500,526,500,526,500,1499,500,526,500,526,500,526,500};
static const uint16_t kTvbgExt350[] = {8993,4497,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,552,579,552,579,1657,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,46885,8993,2235,579};
static const uint16_t kTvbgExt351[] = {8993,4497,605,500,605,500,605,500,605,500,605,500,605,500,605,500,605,500,605,1604,605,500,605,500,605,500,605,500,605,1604,605,1604,605,1604,605,1604,605,1604,605,1604,605,1604,605,1604,605,500,605,1604,605,1604,605,1604,605,1604,605,500,605,1604,605,500,605,500,605,1604,605,500,605,500,605,500,605,1604,605,500,605,1604,605,1604,605,500,605,1604,605,1604,605,1604,605,23009,8993,4497,605};
static const uint16_t kTvbgExt352[] = {1125,1098,6668};
static const uint16_t kTvbgExt353[] = {868,894,868,894,1762,1788,868,894,1762,894,868,894,868,894,868,1788,868,894,1762,1788,868};
static const uint16_t kTvbgExt354[] = {2663,860,472,860,472,444,472,444,1332,1304,444,444,444,444,888,888,444,444,444,444,444,444,888,444,444,888,444,444,444,444,888,444,444,444,444};
static const uint16_t kTvbgExt355[] = {8993,4497,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,552,579,1657,579,552,579,1657,579,552,579,552,579,552,579,552,579,1657,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,41337,8993,2235,579};
static const uint16_t kTvbgExt356[] = {8993,4497,579,1657,579,552,579,1657,579,552,579,552,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt357[] = {8993,4497,579,552,579,1657,579,552,579,552,579,1657,579,552,579,552,579,552,579,552,579,1657,579,552,579,552,579,1657,579,552,579,552,579,552,579,1657,579,1657,579,552,579,1657,579,1657,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,552,579,1657,579,1657,579,1657,579,44650,8993,2235,579};
static const uint16_t kTvbgExt358[] = {3513,3594,892,838,892,2648,892,838,892,2648,892,838,892,838,892,838,892,2648,892,838,892,2648,892,838,892,838,892,2648,892,838,892,2648,892,838,892,2648,892,2648,892,2648,892,838,892,2648,892,838,892,2648,892,2648,892};
static const uint16_t kTvbgExt359[] = {8993,4497,579,552,579,552,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,1657,579,1657,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,46885,8993,2235,579};
static const uint16_t kTvbgExt360[] = {4497,4497,552,1683,552,1683,552,1683,552,579,552,579,552,579,552,579,552,579,552,1683,552,1683,552,1683,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,1683,552,1683,552,579,552,579,552,579,552,579,552,1683,552,1683,552,579,552,579,552,1683,552,1683,552,1683,552,1683,552,43993,4497,4497,552,579,552};
static const uint16_t kTvbgExt361[] = {8993,4497,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,552,579,552,579,1657,579,552,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt362[] = {8993,4497,579,552,579,552,579,552,579,552,579,1657,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,552,579,1657,579,552,579,552,579,1657,579,552,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt363[] = {8993,4497,579,1657,579,1657,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,552,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,42441,8993,2235,579};
static const uint16_t kTvbgExt364[] = {8993,4497,579,1657,579,1657,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,552,579,552,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,42441,8993,2235,579};
static const uint16_t kTvbgExt365[] = {1867,5759,447,815};
static const uint16_t kTvbgExt366[] = {8704,4379,504,1247,504,1247,504,1247,504,1247,504,1247,504,1247,504,1247,504,1247,504,3025,504,3025,504,1247,504,3025,504,1247,504,3025,504,1247,504,1247,504,1247,504,1247,504,1247,504,1247,504,1247,504,1247,504,3025,504,3025,504,3025,504,3025,504,3025,504,3025,504,3025,504,3025,504,1247,504,1247,504};
static const uint16_t kTvbgExt367[] = {526,1578,526,1578,526,526,526,526,526,526,526,526,526,526,526,526,526,1578,526,1578,526,1578,526,526,526,1578,526,526,526,526,526,526,526};
static const uint16_t kTvbgExt368[] = {8993,4497,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,552,579,1657,579,552,579,552,579,552,579,552,579,1657,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,39102,8993,2235,579};
static const uint16_t kTvbgExt369[] = {8993,4497,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,1657,579,552,579,1657,579,552,579,1657,579,552,579,552,579,552,579,552,579,1657,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,41337,8993,2235,579};
static const uint16_t kTvbgExt370[] = {8993,4497,579,552,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,40233,8993,2235,579};
static const uint16_t kTvbgExt371[] = {7994,3997,500,526,500,526,500,526,500,1499,500,526,500,526,500,526,500,526,500,3997,500,526,500,526,500,1499,500,1499,500,1499,500,526,500,526,500,526,500};
static const uint16_t kTvbgExt372[] = {8993,4497,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt373[] = {486,8146,486,8146,486,8146,486,8146,486,8146,486,5289,486,8146,486,8146,486,8146,486,8146,486,8146,486};
static const uint16_t kTvbgExt374[] = {486,5289,486,8146,486,8146,486,8146,486,8146,486,5289,486,8146,486,8146,486,8146,486,5289,486,8146,486};
static const uint16_t kTvbgExt375[] = {486,8146,486,5289,486,8146,486,5289,486,8146,486,5289,486,8146,486,8146,486,8146,486,5289,486,8146,486};
static const uint16_t kTvbgExt376[] = {8993,4497,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,552,579,552,579,1657,579,552,579,1657,579,552,579,552,579,552,579,1657,579,1657,579,552,579,44650,8993,2235,579};
static const uint16_t kTvbgExt377[] = {8993,4497,579,552,579,1657,579,1657,579,552,579,552,579,552,579,552,579,1657,579,1657,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,552,579,1657,579,43546,8993,2235,579};
static const uint16_t kTvbgExt378[] = {8993,4497,579,552,579,1657,579,1657,579,552,579,552,579,552,579,552,579,1657,579,1657,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,552,579,552,579,552,579,1657,579,1657,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,552,579,552,579,1657,579,43546,8993,2235,579};
static const uint16_t kTvbgExt379[] = {8993,4497,552,1683,552,1683,552,552,552,552,552,552,552,552,552,552,552,1683,552,1683,552,552,552,1683,552,552,552,1683,552,552,552,1683,552,552,552,552,552,552,552,552,552,552,552,1683,552,552,552,552,552,1683,552,1683,552,1683,552,1683,552,1683,552,552,552,1683,552,1683,552,552,552};
static const uint16_t kTvbgExt380[] = {8993,4497,579,552,579,552,579,552,579,1657,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt381[] = {1262,421,1262,421,1262,421,421,1262,421,1262,1262,421,421,1262,421,1262,421,1262,421,1262,421,1262,1262,33632,1262,421,1262,421,1262,421,421,1262,421,1262,1262,421,421,1262,421,1262,421,1262,421,1262,421,1262,1262};
static const uint16_t kTvbgExt382[] = {8996,4511,557,557,557,557,557,557,557,557,557,557,557,557,557,557,557,557,557,1672,557,1672,557,1672,557,1672,557,1672,557,557,557,557,557,557,557,557,557,1672,557,557,557,557,557,1672,557,557,557,557,557,557,557,1672,557,557,557,1672,557,1672,557,557,557,1672,557,1672,557,1672,557};
static const uint16_t kTvbgExt383[] = {8993,4497,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt384[] = {8993,4497,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,552,579,1657,579,552,579,1657,579,552,579,552,579,1657,579,552,579,1657,579,552,579,1657,579,552,579,1657,579,1657,579,552,579,1657,579,41337,8993,2235,579};
static const uint16_t kTvbgExt385[] = {8993,4497,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,552,579,552,579,1657,579,552,579,552,579,1657,579,552,579,552,579,1657,579,1657,579,552,579,1657,579,1657,579,552,579,1657,579,41337,8993,2235,579};
static const uint16_t kTvbgExt386[] = {5997,1221,1168,1221,584,610,1168,610,584,610,584,610,584,1221,1168,1221,1168,1221,584,30040,2999,1221,1168,1221,584,610,1168,610,584,610,584,610,584,1221,1168,1221,1168,1221,584};
static const uint16_t kTvbgExt387[] = {5997,1221,1168,1221,584,610,1168,610,584,610,584,610,584,610,1168,1221,1168,610,584,30040,2999,1221,1168,1221,584,610,1168,610,584,610,584,610,584,610,1168,1221,1168,610,584};
static const uint16_t kTvbgExt388[] = {5997,1221,1168,1221,584,610,584,610,584,1221,584,610,584,610,584,1221,584,1221,584,30040,2999,1221,1168,1221,584,610,584,610,584,1221,584,610,584,610,584,1221,584,1221,584};
static const uint16_t kTvbgExt389[] = {8993,4497,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,552,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,44650,8993,2235,579};
static const uint16_t kTvbgExt390[] = {4628,4497,552,605,552,605,552,605,552,605,552,605,552,605,552,605,552,1709,552,605,552,605,552,605,552,605,552,605,552,605,552,605,552,1709,552,1709,552,1709,552,605,552,605,552,1709,552,605,552,605,552,605,552,605,552,605,552,1709,552,1709,552,605,552,1709,552,1709,552,1709,552,39996,4602,4497,631,1657,631};
static const uint16_t kTvbgExt391[] = {8993,4497,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,41337,8993,2235,579};
static const uint16_t kTvbgExt392[] = {2636,888,444,444,444,444,444,888,444,888,1332,888,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,888,444,444,444,444,888,444,444,888,888,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,888};
static const uint16_t kTvbgExt393[] = {1776,888,888,888,888,888,888,888,888,1776,888,888,888,888,888,888,888,888,1776,888,888,888,888};
static const uint16_t kTvbgExt394[] = {868,894,868,894,1762,894,868,894,868,894,868,894,868,1788,1762,894,868,894,868,1788,1762};
static const uint16_t kTvbgExt395[] = {8993,4497,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,552,579,552,579,1657,579,552,579,1657,579,552,579,552,579,552,579,552,579,1657,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,42441,8993,2235,579};
static const uint16_t kTvbgExt396[] = {3471,1736,421,421,421,1288,421,421,421,1288,421,421,421,1288,421,421,421,1288,421,421,421,1288,421,421,421,1288,421,1288,421,421,421,1288,421,421,421,1288,421,1288,421,1288,421,1288,421,421,421,1288,421,421,421,421,421,421,421,1288,421,1288,421,421,421,1288,421,421,421,421,421,421,421,421,421,421,421,421,421,421,421,1288,421,421,421,421,421,421,421,1288,421,421,421,421,421,421,421,1288,421,421,421,1288,421,421,421};
static const uint16_t kTvbgExt397[] = {7994,3997,500,526,500,1499,500,526,500,526,500,526,500,526,500,1499,500,1499,500,3997,500,526,500,1499,500,1499,500,1499,500,526,500,526,500,526,500,526,500};
static const uint16_t kTvbgExt398[] = {2802,805,499,832,499,416,499,416,1387,1304,499,388,999,388,499,805,499,388,499,388,499,388,499,388,499,388,499,388,499,388,999,388,499,805,499,388,499};
static const uint16_t kTvbgExt399[] = {2409,602,1204,602,1204,602,1204,602,1204,602,602,602,1204,602,602,602,602,602,1204,602,602,602,1204,602,1204,602,602,602,1204,602,602,602,602,602,602,602,1204,602,1204,602,1204};
static const uint16_t kTvbgExt400[] = {2409,602,602,602,1204,602,1204,602,1204,602,602,602,1204,602,602,602,602,602,1204,602,602,602,1204,602,1204,602,602,602,1204,602,602,602,602,602,602,602,1204,602,1204,602,1204};
static const uint16_t kTvbgExt401[] = {2409,602,1204,602,602,602,1204,602,602,602,1204,602,602,602,602,602,602,602,1204,602,602,602,1204,602,1204,602,602,602,1204,602,602,602,602,602,602,602,1204,602,1204,602,1204};
static const uint16_t kTvbgExt402[] = {998,998,998,998,998,998,998,2993,998,998,998,2993,998,998,998,2993,998,998,998,998,998,37009,998,998,998,998,998,998,998,2993,998,998,998,2993,998,998,998,2993,998,998,998,998,998,65535,998,998,998,998,998,998,998,2993,998};
static const uint16_t kTvbgExt403[] = {4497,4497,605,1657,605,1657,605,1657,605,500,605,500,605,500,605,500,605,500,605,1657,605,1657,605,1657,605,500,605,500,605,500,605,500,605,500,605,500,605,500,605,500,605,1657,605,500,605,500,605,500,605,500,605,1657,605,1657,605,1657,605,500,605,1657,605,1657,605,1657,605,1657,605};
static const uint16_t kTvbgExt404[] = {4497,4497,605,1657,605,1657,605,1657,605,500,605,500,605,500,605,500,605,500,605,1657,605,1657,605,1657,605,500,605,500,605,500,605,500,605,500,605,1657,605,500,605,1657,605,500,605,500,605,500,605,500,605,500,605,500,605,1657,605,500,605,1657,605,1657,605,1657,605,1657,605,1657,605};
static const uint16_t kTvbgExt405[] = {4497,4497,552,1683,552,1683,552,579,552,1683,552,579,552,579,552,579,552,579,552,1683,552,1683,552,579,552,1683,552,579,552,579,552,579,552,579,552,579,552,1683,552,579,552,1683,552,579,552,579,552,579,552,579,552,1683,552,579,552,1683,552,579,552,1683,552,1683,552,1683,552,1683,552,43993,4497,4497,552,579,552};
static const uint16_t kTvbgExt406[] = {2423,2788,1199,1199,1199,2788,1199,1199,1199,2788,1199,1199,1199,2788,1199,2788,1199,1199,1199,2788,1199,1199,1199,1199,1199,1199,1199,2788,1199,1199,1199,2788,1199,1199,1199};
static const uint16_t kTvbgExt407[] = {526,1578,526,1578,526,1578,526,526,526,526,526,526,526,1578,526,526,526,1578,526,1578,526,1578,526,526,526,1578,526,526,526,526,526,1578,526};
static const uint16_t kTvbgExt408[] = {526,1578,526,1578,526,1578,526,526,526,526,526,526,526,1578,526,526,526,526,526,1578,526,526,526,1578,526,1578,526,526,526,526,526,526,526};
static const uint16_t kTvbgExt409[] = {2663,860,472,860,472,444,472,444,1332,1304,444,444,444,444,444,444,444,444,888,888,444,444,888,444,444,888,444,444,444,444,888,444,444,444,444};
static const uint16_t kTvbgExt410[] = {8993,4497,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,552,579,552,579,1657,579,1657,579,1657,579,552,579,552,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,1657,579,1657,579,552,579,41337,8993,2235,579};
static const uint16_t kTvbgExt411[] = {8993,4497,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,552,579,1657,579,1657,579,552,579,552,579,1657,579,1657,579,552,579,1657,579,552,579,552,579,1657,579,1657,579,552,579,41337,8993,2235,579};
static const uint16_t kTvbgExt412[] = {8993,4497,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,41337,8993,2235,579};
static const uint16_t kTvbgExt413[] = {158,4891,158,4891,158,7442,158,4891,158,4891,158,4891,158,4891,158,7442,158,4891,158,7442,158,4891,158};
static const uint16_t kTvbgExt414[] = {3513,3594,892,838,892,838,892,838,892,2648,892,838,892,2648,892,838,892,838,892,838,892,838,892,838,892,2648,892,2648,892,2648,892,2648,892,838,892,2648,892,838,892,2648,892,2648,892,2648,892,2648,892,2648,892,838,892};
static const uint16_t kTvbgExt415[] = {1657,6732,815,815,815,1657,815,815,1657,815,815,3287,815,815,1657,65535,1657,6732,815,815,815,815,2472,2472,815,3287,815,1657,815};
static const uint16_t kTvbgExt416[] = {1657,6732,815,815,3287,3287,1657,1657,1657,815,1657,65535,1657,6732,815,815,1657,815,3287,815,1657,1657,1657,1657,815};
static const uint16_t kTvbgExt417[] = {8993,4497,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt418[] = {8993,4497,579,1657,579,552,579,552,579,1657,579,552,579,552,579,1657,579,552,579,552,579,1657,579,1657,579,552,579,1657,579,1657,579,552,579,1657,579,552,579,552,579,1657,579,1657,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,552,579,552,579,1657,579,1657,579,552,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt419[] = {314,2133,314,2133,314,2133,314,909,314,909,314,2133,314,2133,314,909,314,909,314,2133,314,909,314,909,314,909,314,909,314,909,314,909,314};
static const uint16_t kTvbgExt420[] = {8388,4207,500,1604,500,1604,500,1604,500,1604,500,1604,500,500,500,500,500,500,500,500,500,1604,500,500,500,1604,500,1604,500,500,500,1604,500,1604,500};
static const uint16_t kTvbgExt421[] = {8388,4207,500,1604,500,1604,500,1604,500,1604,500,1604,500,500,500,500,500,500,500,1604,500,500,500,1604,500,1604,500,1604,500,500,500,1604,500,1604,500};
static const uint16_t kTvbgExt422[] = {8388,4207,500,1604,500,1604,500,1604,500,1604,500,1604,500,500,500,500,500,500,500,1604,500,1604,500,1604,500,500,500,1604,500,500,500,1604,500,1604,500};
static const uint16_t kTvbgExt423[] = {8993,4497,579,1657,579,1657,579,552,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,1657,579,552,579,552,579,552,579,552,579,1657,579,552,579,1657,579,552,579,552,579,552,579,552,579,1657,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,43546,8993,2235,579};
static const uint16_t kTvbgExt424[] = {8993,4497,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,41337,8993,2235,579};
static const uint16_t kTvbgExt425[] = {8993,4497,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,552,579,1657,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt426[] = {8993,4497,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,1657,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt427[] = {8993,4497,579,552,579,1657,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,1657,579,552,579,1657,579,1657,579,552,579,552,579,1657,579,552,579,552,579,1657,579,552,579,552,579,41337,8993,2235,579};
static const uint16_t kTvbgExt428[] = {8993,4497,579,552,579,1657,579,1657,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,552,579,1657,579,552,579,1657,579,1657,579,552,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt429[] = {8993,4497,579,552,579,552,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,1657,579,1657,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt430[] = {8993,4497,579,552,579,1657,579,552,579,552,579,552,579,552,579,1657,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,39102,8993,2235,579};
static const uint16_t kTvbgExt431[] = {471,2031,471,2031,471,2031,471,2031,471,2031,471,2031,471,2031,471,4562,471,4562,471,4562,471,2031,471,4562,471};
static const uint16_t kTvbgExt432[] = {8993,4497,579,552,579,552,579,1657,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,552,579,1657,579,552,579,1657,579,1657,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,1657,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,41337,8993,2235,579};
static const uint16_t kTvbgExt433[] = {4497,4497,552,1683,552,1683,552,1683,552,552,552,552,552,552,552,552,552,552,552,1683,552,1683,552,1683,552,552,552,552,552,552,552,552,552,552,552,552,552,552,552,1683,552,552,552,552,552,552,552,552,552,552,552,1683,552,1683,552,552,552,1683,552,1683,552,1683,552,1683,552,1683,552};
static const uint16_t kTvbgExt434[] = {8993,4497,579,1657,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt435[] = {8993,4497,579,1657,579,552,579,552,579,1657,579,552,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,552,579,1657,579,1657,579,552,579,552,579,552,579,1657,579,1657,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,552,579,552,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt436[] = {19994,3999,500,1999,500,1999,500,1999,500,1999,500,1000,500,1000,500,1999,500,1999,500,1999,500,1000,500,1999,500,1999,500,1000,500,1000,500,1000,500,1000,500,1999,500,1999,500,1000,500,1000,500,1000,500,1999,500,1000,500,1000,500};
static const uint16_t kTvbgExt437[] = {19994,3999,500,1999,500,1999,500,1999,500,1999,500,1000,500,1000,500,1999,500,1999,500,1999,500,1000,500,1999,500,1000,500,1000,500,1000,500,1000,500,1000,500,1999,500,1999,500,1000,500,1000,500,1000,500,1999,500,1000,500,1999,500};
static const uint16_t kTvbgExt438[] = {8993,4497,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,552,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt439[] = {4497,4497,552,1683,552,1683,552,1683,552,552,552,552,552,552,552,552,552,552,552,1683,552,1683,552,1683,552,552,552,552,552,552,552,552,552,552,552,1683,552,1683,552,1683,552,552,552,552,552,552,552,552,552,552,552,552,552,552,552,552,552,1683,552,1683,552,1683,552,1683,552,1683,552};
static const uint16_t kTvbgExt440[] = {3392,1604,473,342,473,342,473,1210,473,342,473,1210,473,342,473,342,473,342,473,1210,473,1210,473,342,473,342,473,342,473,1210,473,1210,473,342,473,342,473,342,473,342,473,342,473,342,473,342,473,342,473,342,473,342,473,342,473,1210,473,342,473,342,473,342,473,342,473,1210,473,342,473,1210,473,342,473,1210,473,342,473,342,473,342,473,1210,473,342,473,1210,473,342,473,342,473,342,473,342,473,342,473,342,473};
static const uint16_t kTvbgExt441[] = {3392,1604,473,342,473,342,473,1210,473,342,473,1210,473,342,473,342,473,342,473,1210,473,1210,473,342,473,342,473,342,473,1210,473,1210,473,342,473,342,473,342,473,342,473,342,473,342,473,342,473,342,473,342,473,342,473,342,473,1210,473,342,473,342,473,342,473,342,473,1210,473,342,473,1210,473,342,473,1210,473,342,473,342,473,342,473,1210,473,1210,473,342,473,342,473,342,473,342,473,342,473,342,473,342,473};
static const uint16_t kTvbgExt442[] = {2636,888,444,444,444,444,444,888,444,888,1332,888,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,888,444,444,444,444,888,444,444,888,888,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,888,888,444,444,888,888,444,444,444};
static const uint16_t kTvbgExt443[] = {2636,888,444,444,444,444,444,888,444,888,1332,888,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,888,444,444,444,444,888,444,444,888,888,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,888,888,444,444,444,444,888,444,444};
static const uint16_t kTvbgExt444[] = {8441,4207,526,1578,526,1578,526,526,526,526,526,1578,526,1578,526,1578,526,526,526,526,526,1578,526,1578,526,526,526,526,526,526,526,526,526,526,526};
static const uint16_t kTvbgExt445[] = {8441,4207,526,1578,526,1578,526,526,526,526,526,1578,526,1578,526,1578,526,526,526,1578,526,526,526,1578,526,526,526,526,526,526,526,526,526,526,526};
static const uint16_t kTvbgExt446[] = {8993,4497,579,1657,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,1657,579,1657,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,552,579,552,579,1657,579,1657,579,1657,579,39102,8993,2235,579};
static const uint16_t kTvbgExt447[] = {8993,4497,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,552,579,552,579,1657,579,552,579,1657,579,552,579,552,579,552,579,552,579,1657,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,44650,8993,2235,579};
static const uint16_t kTvbgExt448[] = {8993,4497,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,552,579,552,579,1657,579,552,579,1657,579,552,579,552,579,552,579,552,579,1657,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,41337,8993,2235,579};
static const uint16_t kTvbgExt449[] = {8993,4497,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,552,579,1657,579,552,579,552,579,1657,579,1657,579,552,579,552,579,552,579,552,579,1657,579,1657,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt450[] = {868,894,868,894,868,894,868,894,868,894,1762,1788,1762,894,868,1788,868,894,1762,894,868};
static const uint16_t kTvbgExt451[] = {8993,4497,579,552,579,552,579,552,579,552,579,1657,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,552,579,1657,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt452[] = {8993,4497,605,500,605,1604,605,500,605,1604,605,500,605,1604,605,500,605,1604,605,1604,605,1604,605,500,605,500,605,500,605,500,605,500,605,500,605,500,605,500,605,500,605,500,605,1604,605,500,605,500,605,500,605,1604,605,1604,605,1604,605,1604,605,500,605,1604,605,1604,605,1604,605};
static const uint16_t kTvbgExt453[] = {5997,1221,1168,1221,1168,610,1168,610,584,1221,584,1221,584,1221,584,1221,1168,1221,584,30040,2999,1221,1168,1221,1168,610,1168,610,584,1221,584,1221,584,1221,584,1221,1168,1221,584};
static const uint16_t kTvbgExt454[] = {5997,1221,1168,1221,1168,610,1168,610,584,1221,584,1221,584,610,584,1221,1168,610,584,30040,2999,1221,1168,1221,1168,610,1168,610,584,1221,584,1221,584,610,584,1221,1168,610,584};
static const uint16_t kTvbgExt455[] = {514,2604,514,548,514,548,514,548,514,548,514,548,514,548,514,548,514,548,514,548,514,19938,514,2672,514,1130,993,1130,514,548,514,548,514,548,514,548,514,548,514,548,514,65535,514,2604,514,548,514,548,514,548,514,548,514,548,514,548,514,548,514,548,514,548,514,34};
static const uint16_t kTvbgExt456[] = {868,894,868,894,1762,1788,868,894,868,894,1762,894,868,894,868,1788,868,894,1762,894,868};
static const uint16_t kTvbgExt457[] = {8993,4497,579,1657,579,1657,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,552,579,1657,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt458[] = {2229,1141,557,557,557,1698,557,557,557,1698,557,557,557,557,557,557,557,557,557,557,557,557,557,1698,557,557,557,557,557,557,557,557,557,557,557};
static const uint16_t kTvbgExt459[] = {868,894,868,894,868,894,1762,894,868,894,868,1788,1762,894,868,894,868,894,868,1788,1762};
static const uint16_t kTvbgExt460[] = {868,894,868,894,868,894,1762,894,868,894,868,1788,1762,894,868,894,868,894,868,894,868,1788,868};
static const uint16_t kTvbgExt461[] = {8993,4497,579,552,579,1657,579,1657,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,552,579,1657,579,552,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt462[] = {8993,4497,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt463[] = {8993,4497,579,1657,579,552,579,1657,579,552,579,552,579,552,579,552,579,1657,579,1657,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,40233,8993,2235,579};
static const uint16_t kTvbgExt464[] = {868,894,868,894,1762,894,868,894,868,894,868,894,868,1788,868,894,1762,1788,868,894,1762};
static const uint16_t kTvbgExt465[] = {7994,3997,500,1499,500,526,500,526,500,526,500,1499,500,526,500,1499,500,1499,500,3997,500,526,500,1499,500,1499,500,1499,500,526,500,526,500,526,500,526,500};
static const uint16_t kTvbgExt466[] = {8993,4497,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,1657,579,552,579,1657,579,552,579,552,579,552,579,1657,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt467[] = {8993,4497,605,1604,605,1604,605,1604,605,1604,605,500,605,1604,605,500,605,1604,605,500,605,500,605,500,605,500,605,1604,605,500,605,1604,605,500,605,1604,605,1604,605,1604,605,500,605,1604,605,500,605,500,605,500,605,500,605,500,605,500,605,1604,605,500,605,1604,605,1604,605,1604,605};
static const uint16_t kTvbgExt468[] = {9019,4523,552,1709,552,1709,552,579,552,1709,552,1709,552,579,552,579,552,579,552,1709,552,579,552,579,552,579,552,579,552,579,552,579,552,1709,552,579,552,579,552,1709,552,1709,552,1709,552,579,552,1709,552,1709,552,1709,552,1709,552,579,552,579,552,1709,552,1709,552,1709,552,579,552,579,552,579,552,1709,552,1709,552,579,552,579,552,579,552,1709,552,1709,552,1709,579,23114,8993,4497,552};
static const uint16_t kTvbgExt469[] = {8993,4497,579,1657,579,552,579,1657,579,552,579,1657,579,552,579,552,579,1657,579,552,579,1657,579,552,579,1657,579,552,579,1657,579,1657,579,552,579,552,579,1657,579,552,579,552,579,1657,579,552,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt470[] = {227,5488,227,8300,227,8300,227,5488,227,8300,227,5488,227,8300,227,8300,227,8300,227,5488,227,8300,227};
static const uint16_t kTvbgExt471[] = {3471,1736,421,421,421,1288,421,421,421,421,421,421,421,421,421,421,421,421,421,421,421,421,421,421,421,421,421,421,421,1288,421,421,421,421,421,421,421,421,421,421,421,421,421,1288,421,421,421,421,421,1288,421,421,421,421,421,421,421,421,421,421,421,421,421,421,421,421,421,1288,421,421,421,1288,421,1288,421,1288,421,1288,421,421,421,421,421,1288,421,421,421,1288,421,1288,421,421,421,1288,421,421,421,1288,421};
static const uint16_t kTvbgExt472[] = {8993,4497,579,552,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,552,579,552,579,1657,579,552,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,41337,8993,2235,579};
static const uint16_t kTvbgExt473[] = {3927,3999,500,1000,500,1999,500,1999,500,1999,500,1000,500,1000,500,1999,500,1000,500,1999,500,1000,500,1999,500,1000,500,1999,500,1000,500,1000,500,1000,500,1999,500,1999,500,1000,500,1999,500,1000,500,1999,500,1000,500,1999,500};
static const uint16_t kTvbgExt474[] = {8993,4497,579,552,579,552,579,552,579,1657,579,1657,579,552,579,552,579,552,579,1657,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,552,579,552,579,1657,579,552,579,1657,579,552,579,552,579,552,579,1657,579,1657,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,41337,8993,2235,579};
static const uint16_t kTvbgExt475[] = {8993,4497,579,552,579,552,579,552,579,1657,579,1657,579,552,579,552,579,552,579,1657,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,1657,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,41337,8993,2235,579};
static const uint16_t kTvbgExt476[] = {8993,4497,579,552,579,552,579,552,579,1657,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,1657,579,552,579,1657,579,552,579,552,579,552,579,1657,579,552,579,552,579,1657,579,552,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt477[] = {158,7442,158,4891,158,4891,158,4891,158,4891,158,4891,158,7442,158,7442,158,7442,158,4891,158,4891,158};
static const uint16_t kTvbgExt478[] = {3392,1604,473,342,473,342,473,1210,473,342,473,1210,473,342,473,342,473,342,473,1210,473,1210,473,342,473,342,473,342,473,1210,473,1210,473,342,473,342,473,342,473,342,473,342,473,342,473,342,473,342,473,342,473,342,473,342,473,1210,473,342,473,342,473,342,473,342,473,1210,473,342,473,1210,473,342,473,1210,473,342,473,342,473,342,473,1210,473,342,473,342,473,342,473,342,473,342,473,342,473,342,473,342,473};
static const uint16_t kTvbgExt479[] = {7994,3997,500,1499,500,526,500,1499,500,526,500,1499,500,526,500,526,500,526,500,3997,500,1499,500,526,500,1499,500,526,500,1499,500,526,500,526,500,526,500};
static const uint16_t kTvbgExt480[] = {8388,4260,500,579,500,579,500,1604,500,1604,500,1604,500,579,500,1604,500,1604,500,4260,500,1604,500,579,500,1604,500,579,500,579,500,579,500,579,500,579,500};
static const uint16_t kTvbgExt481[] = {8993,4497,579,552,579,552,579,552,579,1657,579,1657,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,552,579,552,579,1657,579,1657,579,1657,579,552,579,1657,579,552,579,552,579,1657,579,552,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt482[] = {8993,4497,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,552,579,1657,579,552,579,552,579,1657,579,552,579,1657,579,552,579,552,579,552,579,552,579,1657,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,42441,8993,2235,579};
static const uint16_t kTvbgExt483[] = {8993,4497,579,552,579,552,579,552,579,1657,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,552,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt484[] = {8993,4497,552,552,552,1683,552,552,552,1683,552,1683,552,1683,552,552,552,1683,552,1683,552,1683,552,552,552,1683,552,552,552,552,552,1683,552,552,552,552,552,552,552,1683,552,1683,552,552,552,552,552,1683,552,552,552,1683,552,1683,552,552,552,552,552,1683,552,1683,552,552,552,1683,552};
static const uint16_t kTvbgExt485[] = {8993,4497,579,552,579,1657,579,1657,579,552,579,1657,579,552,579,552,579,1657,579,1657,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,552,579,552,579,552,579,1657,579,1657,579,552,579,552,579,552,579,552,579,1657,579,1657,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt486[] = {2423,2788,1199,1199,1199,1199,1199,2788,1199,2788,1199,1199,1199,2788,1199,2788,1199,2788,1199,1199,1199,2788,1199,1199,1199,2788,1199,1199,1199,1199,1199,1199,1199,1199,1199};
static const uint16_t kTvbgExt487[] = {2423,2788,1199,1199,1199,1199,1199,2788,1199,2788,1199,1199,1199,2788,1199,2788,1199,2788,1199,1199,1199,2788,1199,2788,1199,1199,1199,1199,1199,1199,1199,2788,1199,1199,1199};
static const uint16_t kTvbgExt488[] = {2423,2788,1199,1199,1199,1199,1199,2788,1199,2788,1199,1199,1199,2788,1199,2788,1199,2788,1199,1199,1199,2788,1199,1199,1199,2788,1199,1199,1199,1199,1199,2788,1199,1199,1199};
static const uint16_t kTvbgExt489[] = {8993,4497,579,552,579,552,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,1657,579,1657,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt490[] = {8993,4497,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,552,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt491[] = {8993,4497,579,552,579,552,579,552,579,1657,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt492[] = {2409,602,602,602,602,602,1204,602,602,602,1204,602,602,602,602,602,1204,602,602,602,602,602,602,602,602};
static const uint16_t kTvbgExt493[] = {4076,3971,473,1998,473,1998,473,1998,473,1998,473,999,473,999,473,1998,473,999,473,1998,473,999,473,1998,473,999,473,999,473,999,473,999,473,999,473,1998,473,1998,473,999,473,1998,473,999,473,1998,473,999,473,1998,473,3971};
static const uint16_t kTvbgExt494[] = {868,894,868,894,1762,894,868,894,868,894,868,1788,1762,894,868,894,868,894,868,894,868,1788,868};
static const uint16_t kTvbgExt495[] = {8993,4497,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,552,579,1657,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,1657,579,552,579,552,579,40233,8993,2235,579};
static const uint16_t kTvbgExt496[] = {8993,4497,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt497[] = {8993,4497,605,1604,605,500,605,500,605,500,605,500,605,500,605,500,605,1604,605,1604,605,500,605,500,605,1604,605,500,605,1604,605,1604,605,1604,605,500,605,500,605,1604,605,500,605,500,605,500,605,500,605,500,605,1604,605,1604,605,500,605,1604,605,1604,605,1604,605,1604,605,1604,605};
static const uint16_t kTvbgExt498[] = {8993,4497,579,552,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,552,579,1657,579,552,579,552,579,1657,579,552,579,1657,579,552,579,1657,579,552,579,1657,579,1657,579,552,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt499[] = {8388,4260,500,1604,500,579,500,579,500,579,500,1604,500,579,500,579,500,579,500,4260,500,579,500,579,500,579,500,1604,500,579,500,579,500,579,500,579,500};
static const uint16_t kTvbgExt500[] = {8388,4260,500,1604,500,579,500,579,500,579,500,1604,500,579,500,579,500,579,500,4260,500,579,500,1604,500,579,500,579,500,579,500,579,500,579,500,579,500};
static const uint16_t kTvbgExt501[] = {8993,4497,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,552,579,552,579,1657,579,552,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,39102,8993,2235,579};
static const uint16_t kTvbgExt502[] = {8993,4497,605,500,605,500,605,1604,605,1604,605,1604,605,500,605,500,605,500,605,1604,605,500,605,500,605,500,605,500,605,1604,605,1604,605,500,605,500,605,500,605,1604,605,1604,605,1604,605,500,605,1604,605,1604,605,1604,605,1604,605,500,605,500,605,1604,605,1604,605,1604,605,500,605,500,605,500,605,1604,605,1604,605,500,605,500,605,500,605,1604,605,1604,605,1604,605,23009,8993,4497,605};
static const uint16_t kTvbgExt503[] = {8388,4260,500,1604,500,579,500,579,500,1604,500,1604,500,1604,500,579,500,579,500,4260,500,579,500,579,500,579,500,579,500,579,500,579,500,579,500,579,500};
static const uint16_t kTvbgExt504[] = {8388,4260,500,1604,500,579,500,579,500,1604,500,1604,500,1604,500,579,500,579,500,4260,500,1604,500,579,500,579,500,579,500,579,500,579,500,579,500,579,500};
static const uint16_t kTvbgExt505[] = {8993,4497,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt506[] = {8993,4497,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,41337,8993,2235,579};
static const uint16_t kTvbgExt507[] = {8993,4497,579,552,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,46885,8993,2235,579};
static const uint16_t kTvbgExt508[] = {8993,4497,579,552,579,1657,579,1657,579,1657,579,552,579,1657,579,1657,579,552,579,1657,579,552,579,552,579,552,579,1657,579,552,579,552,579,1657,579,552,579,552,579,1657,579,552,579,1657,579,552,579,552,579,552,579,1657,579,1657,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt509[] = {8993,4497,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,1657,579,552,579,552,579,552,579,1657,579,1657,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt510[] = {868,894,868,894,1762,894,868,894,868,894,868,894,868,1788,868,894,1762,894,868,1788,1762};
static const uint16_t kTvbgExt511[] = {8993,4497,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,552,579,1657,579,1657,579,552,579,1657,579,1657,579,552,579,552,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,1657,579,1657,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,43546,8993,2235,579};
static const uint16_t kTvbgExt512[] = {8993,4497,579,1657,579,552,579,1657,579,552,579,552,579,552,579,552,579,1657,579,552,579,552,579,552,579,552,579,1657,579,1657,579,552,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,45781,8993,2235,579};
static const uint16_t kTvbgExt513[] = {8993,4497,579,1657,579,552,579,1657,579,552,579,552,579,552,579,552,579,1657,579,552,579,552,579,552,579,552,579,1657,579,1657,579,552,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,46885,8993,2235,579};
static const uint16_t kTvbgExt514[] = {8993,4497,579,1657,579,552,579,1657,579,552,579,552,579,552,579,552,579,1657,579,552,579,552,579,552,579,552,579,1657,579,1657,579,552,579,552,579,1657,579,552,579,1657,579,552,579,1657,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,45781,8993,2235,579};
static const uint16_t kTvbgExt515[] = {868,894,868,894,1762,894,868,1788,1762,1788,1762,894,868,1788,868,894,1762,894,868};
static const uint16_t kTvbgExt516[] = {8993,4497,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,1657,579,552,579,1657,579,552,579,1657,579,552,579,552,579,552,579,552,579,1657,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt517[] = {8993,4497,605,1604,605,500,605,500,605,1604,605,1604,605,500,605,500,605,500,605,1604,605,500,605,500,605,500,605,500,605,500,605,1604,605,1604,605,500,605,500,605,1604,605,1604,605,1604,605,500,605,1604,605,1604,605,1604,605,1604,605,500,605,500,605,1604,605,1604,605,1604,605,500,605,500,605,500,605,1604,605,1604,605,500,605,500,605,500,605,1604,605,1604,605,1604,605,23009,8993,4497,605};
static const uint16_t kTvbgExt518[] = {499,2597,499,999,999,499,499,499,499,499,499,499,499,499,499,499,499,499,499,499,499,499,499,499,499,499,499,499,499,499,499,14415,499,2597,499,999,499,499,999,499,499,999,499,499,499,499,499,499,999,999,499,499,499,499,499,499,499,499,499,499,499,65535,499,2597,499,999,999,499,499,499,499,499,499,499,499,499,499,499,499,499,499,499,499,499,499,499,499,499,499,499,499,499,499,33};
static const uint16_t kTvbgExt519[] = {8993,4497,579,1657,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt520[] = {8993,4497,579,552,579,1657,579,552,579,552,579,552,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,552,579,1657,579,552,579,552,579,1657,579,552,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,44650,8993,2235,579};
static const uint16_t kTvbgExt521[] = {3392,3392,841,2498,841,841,841,2498,841,2498,841,841,841,2498,841,841,841,2498,841,2498,841,841,841,841,841,841,841,841,841,2498,841,841,841,2498,841,841,841,841,841,2498,841,841,841,841,841,2498,841,2498,841,2498,841};
static const uint16_t kTvbgExt522[] = {3392,3392,841,2498,841,841,841,2498,841,2498,841,841,841,2498,841,2498,841,2498,841,2498,841,841,841,841,841,841,841,841,841,2498,841,841,841,2498,841,841,841,841,841,841,841,841,841,841,841,2498,841,2498,841,2498,841};
static const uint16_t kTvbgExt523[] = {3392,3392,841,2498,841,2498,841,2498,841,2498,841,2498,841,2498,841,2498,841,841,841,841,841,841,841,841,841,841,841,841,841,841,841,841,841,841,841,841,841,841,841,841,841,2498,841,2498,841,2498,841,2498,841,2498,841};
static const uint16_t kTvbgExt524[] = {8388,4260,500,579,500,1604,500,579,500,579,500,579,500,579,500,579,500,579,500,4260,500,579,500,579,500,579,500,1604,500,579,500,579,500,579,500,579,500};
static const uint16_t kTvbgExt525[] = {8388,4260,500,579,500,1604,500,579,500,579,500,579,500,579,500,579,500,579,500,4260,500,579,500,579,500,579,500,579,500,579,500,579,500,579,500,579,500};
static const uint16_t kTvbgExt526[] = {8388,4260,500,1604,500,1604,500,579,500,579,500,579,500,579,500,579,500,579,500,4260,500,579,500,579,500,579,500,579,500,579,500,579,500,579,500,579,500};
static const uint16_t kTvbgExt527[] = {1657,841,815,1709,815,841,815,841,815,841,815,841,815,841,815,841,1657,841,815,1709,815,841,815};
static const uint16_t kTvbgExt528[] = {3392,1604,473,342,473,342,473,1210,473,342,473,1210,473,342,473,342,473,342,473,1210,473,1210,473,342,473,342,473,342,473,1210,473,1210,473,342,473,342,473,342,473,342,473,342,473,342,473,342,473,342,473,342,473,342,473,1210,473,1210,473,342,473,342,473,342,473,342,473,1210,473,342,473,1210,473,1210,473,342,473,342,473,342,473,342,473,1210,473,342,473,342,473,342,473,342,473,342,473,342,473,342,473,342,473};
static const uint16_t kTvbgExt529[] = {8993,4497,579,1657,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,552,579,1657,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt530[] = {8993,4497,579,1657,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,1657,579,552,579,552,579,1657,579,552,579,552,579,1657,579,552,579,552,579,1657,579,1657,579,552,579,1657,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt531[] = {8993,4497,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,552,579,1657,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,552,579,1657,579,552,579,1657,579,1657,579,552,579,552,579,552,579,1657,579,552,579,1657,579,552,579,552,579,43546,8993,2235,579};
static const uint16_t kTvbgExt532[] = {4497,4497,552,552,552,552,552,552,552,1683,552,552,552,552,552,552,552,552,552,552,552,552,552,552,552,1683,552,552,552,552,552,552,552,552,552,1683,552,1683,552,552,552,1683,552,552,552,552,552,552,552,552,552,552,552,552,552,1683,552,552,552,1683,552,1683,552,1683,552,1683,552,48989,4497,4497,552,1683,552};
static const uint16_t kTvbgExt533[] = {7994,3997,500,526,500,1499,500,1499,500,526,500,1499,500,526,500,526,500,526,500,3997,500,1499,500,526,500,1499,500,526,500,1499,500,526,500,526,500,526,500};
static const uint16_t kTvbgExt534[] = {232,782,203,289,203,289,203,782,203,782,203,782,203,782,203,782,203,782,203,782,203,782,203,782,203,289,203,289,203,289,203,289,203,782,203,782,203,289,203,289,203,289,203,289,203,289,203,289,203,289,203,289,203,289,203,289,203,289,203,289,203,289,203,289,203,289,203,289,203,289,203,289,203,782,203,782,203,289,203,289,203};
static const uint16_t kTvbgExt535[] = {7994,3997,500,526,500,526,500,1499,500,526,500,526,500,526,500,526,500,526,500,3997,500,526,500,1499,500,526,500,526,500,526,500,526,500,526,500,526,500};
static const uint16_t kTvbgExt536[] = {8993,4497,605,1604,605,500,605,1604,605,1604,605,1604,605,500,605,500,605,500,605,1604,605,500,605,500,605,500,605,500,605,500,605,1604,605,500,605,500,605,500,605,1604,605,1604,605,1604,605,500,605,1604,605,1604,605,1604,605,1604,605,1604,605,1604,605,500,605,1604,605,1604,605,500,605,500,605,500,605,500,605,500,605,1604,605,500,605,500,605,1604,605,1604,605,1604,605,23009,8993,4497,605};
static const uint16_t kTvbgExt537[] = {8388,4260,500,579,500,1604,500,1604,500,1604,500,579,500,1604,500,1604,500,1604,500,4260,500,579,500,1604,500,1604,500,1604,500,579,500,579,500,579,500,579,500};
static const uint16_t kTvbgExt538[] = {8993,4497,579,552,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,1657,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt539[] = {8993,4497,605,500,605,1604,605,1604,605,500,605,500,605,500,605,500,605,1604,605,500,605,1604,605,500,605,500,605,500,605,500,605,500,605,500,605,1604,605,500,605,500,605,1604,605,500,605,500,605,1604,605,500,605,500,605,1604,605,1604,605,500,605,1604,605,1604,605,500,605,1604,605};
static const uint16_t kTvbgExt540[] = {158,7442,158,4891,158,4891,158,7442,158,7442,158,7442,158,7442,158,4891,158,7442,158,7442,158,7442,158};
static const uint16_t kTvbgExt541[] = {8993,4497,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,552,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,552,579,1657,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,41337,8993,2235,579};
static const uint16_t kTvbgExt542[] = {8993,4497,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,42441,8993,2235,579};
static const uint16_t kTvbgExt543[] = {3471,1736,421,1288,421,1288,421,421,421,421,421,421,421,1288,421,421,421,421,421,1288,421,1288,421,421,421,1288,421,421,421,421,421,1288,421,1288,421,421,421,1288,421,1288,421,421,421,421,421,1288,421,421,421,421,421,421,421,1288,421,421,421,421,421,421,421,421,421,1288,421,421,421,421,421,421,421,421,421,421,421,1288,421,421,421,421,421,1288,421,421,421,1288,421,421,421,421,421,421,421,421,421,421,421,421,421};
static const uint16_t kTvbgExt544[] = {8993,4497,579,1657,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,552,579,552,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,1657,579,552,579,552,579,552,579,1657,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt545[] = {8993,4497,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,552,579,41337,8993,2235,579};
static const uint16_t kTvbgExt546[] = {888,888,1776,888,888,888,888,888,888,1776,1776,888,888,888,888,1776,888,888,1776,888,888};
static const uint16_t kTvbgExt547[] = {4497,4497,605,1657,605,1657,605,1657,605,500,605,500,605,500,605,500,605,500,605,1657,605,1657,605,1657,605,500,605,500,605,500,605,500,605,500,605,1657,605,1657,605,1657,605,1657,605,500,605,500,605,500,605,500,605,500,605,500,605,500,605,500,605,1657,605,1657,605,1657,605,1657,605};
static const uint16_t kTvbgExt548[] = {8993,4497,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,1657,579,552,579,1657,579,552,579,552,579,1657,579,1657,579,1657,579,552,579,1657,579,552,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt549[] = {250,1803,250,1803,250,805,250,805,250,805,250,805,250,1803,250,1803,250,805,250,1803,250,805,250,805,250,805,250,1803,250,805,250,43002,250,1803,250,1803,250,805,250,805,250,805,250,1803,250,805,250,805,250,1803,250,805,250,1803,250,1803,250,1803,250,805,250,1803,250};
static const uint16_t kTvbgExt550[] = {8993,4497,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt551[] = {8993,4497,579,552,579,552,579,552,579,552,579,1657,579,552,579,1657,579,552,579,1657,579,552,579,1657,579,1657,579,552,579,1657,579,552,579,1657,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,41337,8993,2235,579};
static const uint16_t kTvbgExt552[] = {8993,4497,579,552,579,552,579,552,579,552,579,1657,579,552,579,1657,579,552,579,1657,579,552,579,1657,579,1657,579,552,579,1657,579,552,579,1657,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,41337,8993,2235,579};
static const uint16_t kTvbgExt553[] = {8993,4497,579,552,579,552,579,552,579,552,579,1657,579,552,579,1657,579,552,579,1657,579,552,579,1657,579,1657,579,552,579,1657,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,41337,8993,2235,579};
static const uint16_t kTvbgExt554[] = {8993,4497,579,552,579,552,579,552,579,1657,579,1657,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,552,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt555[] = {868,894,868,894,1762,894,868,894,868,894,868,894,868,894,868,894,868,894,868,894,868,894,868,1788,868};
static const uint16_t kTvbgExt556[] = {8441,4207,526,1578,526,1578,526,526,526,526,526,526,526,526,526,526,526,526,526,1578,526,1578,526,1578,526,526,526,526,526,526,526,526,526,526,526};
static const uint16_t kTvbgExt557[] = {8441,4207,526,1578,526,1578,526,526,526,526,526,526,526,526,526,526,526,526,526,526,526,1578,526,1578,526,526,526,526,526,526,526,526,526,526,526};
static const uint16_t kTvbgExt558[] = {8993,4497,579,552,579,1657,579,552,579,552,579,1657,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,552,579,1657,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,37997,8993,2235,579};
static const uint16_t kTvbgExt559[] = {3513,3594,892,2648,892,838,892,2648,892,2648,892,838,892,2648,892,838,892,2648,892,2648,892,838,892,838,892,838,892,838,892,2648,892,838,892,2648,892,838,892,838,892,2648,892,838,892,838,892,2648,892,2648,892,2648,892};
static const uint16_t kTvbgExt560[] = {3513,3594,892,2648,892,838,892,2648,892,2648,892,838,892,2648,892,2648,892,2648,892,2648,892,838,892,838,892,838,892,838,892,2648,892,838,892,2648,892,838,892,838,892,838,892,838,892,838,892,2648,892,2648,892,2648,892};
static const uint16_t kTvbgExt561[] = {8993,4497,552,1683,552,1683,552,1683,552,552,552,552,552,552,552,1683,552,1683,552,552,552,1683,552,552,552,1683,552,552,552,1683,552,1683,552,1683,552,552,552,552,552,552,552,1683,552,1683,552,552,552,552,552,552,552,1683,552,552,552,1683,552,552,552,1683,552,552,552,552,552,552,552,41074,8993,4497,552,1683,552,1683,552,1683,552,552,552,552,552,552,552,1683,552,1683,552,552,552,1683,552,552,552,1683,552,552,552,1683,552,1683,552,1683,552,552,552,552,552,552,552,1683,552,1683,552,552,552,552,552,1683,552,1683,552,1683,552,1683,552,552,552,552,552,1683,552,1683,552,552,552};
static const uint16_t kTvbgExt562[] = {8993,4497,552,1683,552,1683,552,1683,552,552,552,552,552,552,552,1683,552,1683,552,552,552,1683,552,552,552,1683,552,552,552,1683,552,1683,552,1683,552,552,552,1683,552,1683,552,552,552,1683,552,552,552,552,552,552,552,1683,552,552,552,1683,552,552,552,1683,552,552,552,552,552,552,552,39943,8993,4497,552,1683,552,1683,552,1683,552,552,552,552,552,552,552,1683,552,1683,552,552,552,1683,552,552,552,1683,552,552,552,1683,552,1683,552,1683,552,552,552,1683,552,1683,552,552,552,1683,552,552,552,552,552,1683,552,1683,552,552,552,552,552,1683,552,552,552,1683,552,1683,552,552,552};
static const uint16_t kTvbgExt563[] = {8993,4497,552,1683,552,1683,552,1683,552,552,552,552,552,552,552,1683,552,1683,552,552,552,1683,552,552,552,1683,552,552,552,1683,552,1683,552,1683,552,1683,552,1683,552,1683,552,552,552,1683,552,552,552,552,552,552,552,1683,552,552,552,1683,552,552,552,1683,552,552,552,552,552,552,552,38839,8993,4497,552,1683,552,1683,552,1683,552,552,552,552,552,552,552,1683,552,1683,552,552,552,1683,552,552,552,1683,552,552,552,1683,552,1683,552,1683,552,1683,552,1683,552,1683,552,552,552,1683,552,552,552,552,552,1683,552,552,552,552,552,552,552,1683,552,552,552,1683,552,1683,552,552,552};
static const uint16_t kTvbgExt564[] = {4511,4511,557,557,557,557,557,557,557,1698,557,557,557,557,557,557,557,557,557,557,557,557,557,557,557,1698,557,557,557,557,557,557,557,557,557,1698,557,1698,557,1698,557,1698,557,557,557,557,557,557,557,557,557,557,557,557,557,557,557,557,557,1698,557,1698,557,1698,557,1698,557,60000,4511,4511,557,1698,557};
static const uint16_t kTvbgExt565[] = {2409,602,1204,602,1204,602,1204,602,1204,602,602,602,1204,602,602,602,602,602,602,602,1204,602,602,602,1204,602,602,602,1204,602,602};
static const uint16_t kTvbgExt566[] = {2409,602,602,602,1204,602,1204,602,1204,602,602,602,1204,602,602,602,602,602,602,602,1204,602,602,602,1204,602,602,602,1204,602,602};
static const uint16_t kTvbgExt567[] = {2409,602,1204,602,602,602,1204,602,602,602,1204,602,602,602,602,602,602,602,602,602,1204,602,602,602,1204,602,602,602,1204,602,602};
static const uint16_t kTvbgExt568[] = {8993,4497,579,1657,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,552,579,1657,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt569[] = {2282,584,557,584,1141,584,557,584,557,1168,557,584,1141,1168,557,1168,1141,584,557,584,557,584,557,584,557,584,557,584,557};
static const uint16_t kTvbgExt570[] = {2282,584,557,584,1141,584,557,584,557,1168,557,1168,557,584,557,584,557,584,557,584,557,584,557,584,557,584,557,584,557};
static const uint16_t kTvbgExt571[] = {8993,4497,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,552,579,1657,579,552,579,552,579,1657,579,552,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,42441,8993,2235,579};
static const uint16_t kTvbgExt572[] = {8993,4497,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,552,579,552,579,1657,579,552,579,552,579,1657,579,552,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,39102,8993,2235,579};
static const uint16_t kTvbgExt573[] = {19994,4106,536,1982,536,1982,536,1982,536,1982,536,982,536,982,536,1982,536,982,536,1982,536,982,536,982,536,1982,536,982,536,982,536,982,536,982,536,1982,536,1982,536,982,536,1982,536,982,536,1982,536,1982,536,982,1000,8194,4302,4695,536,1982,536,1982,536,1982,536,1982,536,982,536,982,536,1982,536,982,536,1982,536,982,536,982,536,1982,536,982,536,982,536,982,536,982,536,1982,536,1982,536,982,536,1982,536,982,536,1982,536,1982,536,982,1000};
static const uint16_t kTvbgExt574[] = {19994,4106,536,1982,536,1982,536,1982,536,1982,536,982,536,982,536,1982,536,982,536,1982,536,982,536,1982,536,982,536,982,536,982,536,982,536,982,536,1982,536,1982,536,982,536,1982,536,982,536,1982,536,982,536,1982,1000,8194,4302,4695,536,1982,536,1982,536,1982,536,1982,536,982,536,982,536,1982,536,982,536,1982,536,982,536,1982,536,982,536,982,536,982,536,982,536,982,536,1982,536,1982,536,982,536,1982,536,982,536,1982,536,982,536,1982,1000};
static const uint16_t kTvbgExt575[] = {9019,4760,526,605,526,605,526,605,526,605,526,605,526,605,526,605,526,1736,526,605,526,605,526,605,526,1736,526,605,526,1736,526,1736,526,1736,526,605,526,605,526,1736,526,605,526,605,526,605,526,605,526,605,526,1736,526,1736,526,605,526,1736,526,1736,526,1736,526,1736,526,1736,526,41363,9019,4760,526,605,526,605,526,605,526,605,526,605,526,605,526,605,526,1736,526,605,526,605,526,605,526,1736,526,605,526,1736,526,1736,526,1736,526,605,526,605,526,605,526,605,526,1736,526,605,526,1736,526,1736,526,1736,526,1736,526,1736,526,1736,526,605,526,1736,526,605,526,605,526,41363,9019,2288,526};
static const uint16_t kTvbgExt576[] = {19994,4106,536,1982,536,1982,536,982,536,982,536,982,536,982,536,1982,536,1982,536,1982,536,982,536,1982,536,1982,536,982,536,982,536,1982,536,1982,536,1982,536,1982,536,982,536,982,536,982,536,1982,536,982,536,982,1000,8194,4302,4695,536,1982,536,1982,536,982,536,982,536,982,536,982,536,1982,536,1982,536,1982,536,982,536,1982,536,1982,536,982,536,982,536,1982,536,1982,536,1982,536,1982,536,982,536,982,536,982,536,1982,536,982,536,982,1000};
static const uint16_t kTvbgExt577[] = {394,605,394,1210,394,2787,394,1709,394,2288,394,1709,394,2288,394,1709,394,2288,394,1709,394,2288,394,605,394,1210,394,1709,394,2288,394,605,394,1210,394,605,394,1210,394,1709,394,2288,394,1709,394,2288,394};
static const uint16_t kTvbgExt578[] = {394,605,394,1210,394,2787,394,1709,394,2288,394,1709,394,2288,394,1709,394,2288,394,1709,394,2288,394,1709,394,2288,394,1709,394,2288,394,1709,394,2288,394,605,394,1210,394,605,394,1210,394,1709,394,2288,394};
static const uint16_t kTvbgExt579[] = {4497,4497,552,552,552,552,552,1683,552,552,552,552,552,552,552,552,552,1683,552,552,552,552,552,1683,552,552,552,552,552,552,552,552,552,1683,552,552,552,1683,552,552,552,552,552,552,552,552,552,552,552,552,552,1683,552,552,552,1683,552,1683,552,1683,552,1683,552,1683,552,1683,552,48989,4497,4497,552,1683,552};
static const uint16_t kTvbgExt580[] = {2409,602,1204,602,1204,602,1204,602,1204,602,602,602,1204,602,602,602,602,602,1204,602,602,602,1204,602,1204,602,1204,602,1204,602,602,602,602,602,1204,602,602,602,602,602,602};
static const uint16_t kTvbgExt581[] = {8993,4497,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,552,579,1657,579,552,579,552,579,1657,579,552,579,552,579,552,579,1657,579,552,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt582[] = {4511,4511,557,557,557,557,557,557,557,557,557,557,557,557,557,1698,557,557,557,557,557,557,557,557,557,557,557,557,557,557,557,1698,557,557,557,557,557,557,557,1698,557,557,557,1698,557,557,557,557,557,557,557,1698,557,1698,557,557,557,1698,557,557,557,1698,557,1698,557,1698,557,60000,4511,4511,557,1698,557};
static const uint16_t kTvbgExt583[] = {8993,4497,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,552,579,552,579,552,579,1657,579,1657,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,552,579,552,579,40233,8993,2235,579};
static const uint16_t kTvbgExt584[] = {8993,4497,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,552,579,1657,579,552,579,552,579,552,579,552,579,1657,579,552,579,1657,579,552,579,40233,8993,2235,579};
static const uint16_t kTvbgExt585[] = {8993,4497,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,552,579,1657,579,552,579,1657,579,1657,579,552,579,552,579,552,579,1657,579,552,579,1657,579,552,579,40233,8993,2235,579};
static const uint16_t kTvbgExt586[] = {8993,4497,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,552,579,1657,579,1657,579,552,579,1657,579,552,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,552,579,1657,579,552,579,552,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,44650,8993,2235,579};
static const uint16_t kTvbgExt587[] = {4628,4497,552,605,552,1709,552,1709,552,605,552,1709,552,605,552,605,552,605,552,605,552,1709,552,1709,552,605,552,1709,552,605,552,605,552,605,552,1709,552,1709,552,1709,552,1709,552,605,552,605,552,605,552,605,552,605,552,605,552,605,552,605,552,1709,552,1709,552,1709,552,1709,552,39996,4602,4497,631,1657,631};
static const uint16_t kTvbgExt588[] = {8993,4497,579,552,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,1657,579,552,579,1657,579,552,579,1657,579,552,579,1657,579,552,579,552,579,1657,579,552,579,1657,579,552,579,40233,8993,2235,579};
static const uint16_t kTvbgExt589[] = {314,2101,314,2101,314,2101,314,909,314,909,314,909,314,2101,314,909,314,909,314,2101,314,909,314,909,314,909,314,909,314,909,314,2101,314,26783,314,2101,314,2101,314,2101,314,909,314,909,314,909,314,2101,314,909,314,909,314,2101,314,909,314,909,314,909,314,909,314,909,314,2101,314};
static const uint16_t kTvbgExt590[] = {8993,4497,579,1657,579,552,579,1657,579,552,579,1657,579,552,579,552,579,552,579,552,579,1657,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,552,579,1657,579,552,579,552,579,1657,579,552,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt591[] = {7994,3997,500,526,500,1499,500,526,500,526,500,526,500,526,500,526,500,526,500,3997,500,1499,500,1499,500,1499,500,1499,500,526,500,526,500,526,500,526,500};
static const uint16_t kTvbgExt592[] = {8388,4260,500,1604,500,579,500,579,500,579,500,579,500,579,500,579,500,579,500,4260,500,579,500,1604,500,1604,500,1604,500,579,500,579,500,579,500,579,500};
static const uint16_t kTvbgExt593[] = {3471,1736,421,421,421,1288,421,421,421,421,421,421,421,421,421,421,421,421,421,421,421,421,421,421,421,421,421,421,421,1288,421,421,421,421,421,421,421,421,421,421,421,421,421,1288,421,1288,421,421,421,1288,421,421,421,421,421,421,421,421,421,421,421,421,421,421,421,421,421,1288,421,421,421,1288,421,1288,421,1288,421,1288,421,421,421,421,421,1288,421,421,421,1288,421,1288,421,421,421,421,421,421,421,1288,421};
static const uint16_t kTvbgExt594[] = {852,2349,413,981,413,981,413,1678,413,1678,413,981,413,1678,413,981,413,981,413,1678,413,981,413,981,413,981,413,1678,413,981,413,1678,413,981,413,1678,413,1678,413,1678,413,981,413,1678,413,981,413,1678,413};
static const uint16_t kTvbgExt595[] = {8993,4497,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt596[] = {8993,4497,579,1657,579,552,579,1657,579,552,579,552,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,552,579,552,579,552,579,1657,579,552,579,552,579,1657,579,552,579,552,579,1657,579,552,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,42441,8993,2235,579};
static const uint16_t kTvbgExt597[] = {502,1606,502,3588,502,3588,502,3588,502,1606,502,1606,502};
static const uint16_t kTvbgExt598[] = {8993,4497,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt599[] = {799,5993,799,2597,799,2597,799,2597,799,5993,799,2597,799,5993,799,5993,799,5993,799,2597,799};
static const uint16_t kTvbgExt600[] = {8993,4497,579,552,579,552,579,1657,579,552,579,552,579,1657,579,552,579,552,579,1657,579,1657,579,552,579,1657,579,1657,579,552,579,1657,579,1657,579,552,579,552,579,552,579,1657,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt601[] = {8993,4497,579,552,579,552,579,1657,579,552,579,552,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,552,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,552,579,552,579,1657,579,1657,579,1657,579,43546,8993,2235,579};
static const uint16_t kTvbgExt602[] = {7994,3997,500,526,500,1499,500,526,500,1499,500,1499,500,1499,500,526,500,526,500,3997,500,526,500,1499,500,1499,500,1499,500,526,500,526,500,526,500,526,500};
static const uint16_t kTvbgExt603[] = {8993,4497,579,552,579,552,579,1657,579,1657,579,552,579,552,579,552,579,552,579,1657,579,1657,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt604[] = {2636,888,388,499,388,499,388,888,388,888,805,83,388,888,388,499,388,499,388,499,388,499,388,499,388,499,388,499,388,499,388,499,388,83,388,888,388,499,388,499,388,83,388,499,388,888,388,499,388,499,388,499,388,499,388,83,388,888,388,499,388,499,388,499,388,499,388,499,388,499,388,499,388,83,388};
static const uint16_t kTvbgExt605[] = {2636,888,388,499,388,499,388,888,388,888,805,83,388,888,388,499,388,499,388,499,388,499,388,499,388,499,388,499,388,499,388,499,388,83,388,888,388,499,388,499,388,83,388,499,388,888,388,499,388,499,388,499,388,499,388,83,388,888,388,499,388,499,388,499,388,499,388,499,388,499,388,499,388,499,388};
static const uint16_t kTvbgExt606[] = {2636,888,388,499,388,499,388,888,388,888,805,83,388,888,388,499,388,499,388,499,388,499,388,499,388,499,388,499,388,499,388,499,388,83,388,888,388,499,388,499,388,83,388,499,388,888,388,499,388,83,388,888,388,499,388,83,388,888,388,499,388,499,388,499,388,499,388,83,388,499,388,888,388,499,388};
static const uint16_t kTvbgExt607[] = {7994,3997,500,526,500,526,500,526,500,1499,500,1499,500,526,500,1499,500,1499,500,3997,500,1499,500,1499,500,526,500,526,500,526,500,526,500,526,500,526,500};
static const uint16_t kTvbgExt608[] = {8993,4497,579,1657,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,1657,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,552,579,1657,579,1657,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt609[] = {3471,1736,421,421,421,1288,421,421,421,1288,421,421,421,1288,421,421,421,1288,421,421,421,1288,421,421,421,1288,421,1288,421,421,421,1288,421,421,421,1288,421,1288,421,1288,421,1288,421,421,421,421,421,421,421,1288,421,421,421,1288,421,421,421,421,421,1288,421,421,421,421,421,421,421,1288,421,1288,421,421,421,1288,421,421,421,421,421,1288,421,421,421,421,421,1288,421,421,421,421,421,421,421,1288,421,1288,421,421,421};
static const uint16_t kTvbgExt610[] = {3471,1736,421,421,421,1288,421,421,421,1288,421,421,421,1288,421,421,421,1288,421,421,421,1288,421,421,421,1288,421,1288,421,421,421,1288,421,421,421,1288,421,1288,421,1288,421,1288,421,421,421,421,421,421,421,1288,421,421,421,1288,421,421,421,421,421,1288,421,421,421,421,421,421,421,421,421,1288,421,421,421,1288,421,421,421,421,421,1288,421,421,421,421,421,1288,421,421,421,421,421,1288,421,1288,421,1288,421,421,421};
static const uint16_t kTvbgExt611[] = {888,888,1776,1776,888,888,888,888,1776,888,888,888,888,888,888,1776,888,888,888,888,1776};
static const uint16_t kTvbgExt612[] = {8993,4497,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,552,579,552,579,1657,579,552,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt613[] = {8993,4497,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,552,579,1657,579,552,579,1657,579,1657,579,552,579,552,579,552,579,1657,579,552,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt614[] = {4497,4497,552,552,552,552,552,552,552,1683,552,1683,552,1683,552,1683,552,1683,552,552,552,552,552,552,552,1683,552,1683,552,1683,552,1683,552,1683,552,1683,552,552,552,1683,552,1683,552,1683,552,1683,552,1683,552,1683,552,552,552,1683,552,552,552,552,552,552,552,552,552,552,552,552,552};
static const uint16_t kTvbgExt615[] = {2636,888,444,444,444,444,444,888,444,888,1332,888,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,888,444,444,888,888,888,888,444,444,888,444,444,444,444,444,444,444,444,888,888,444,444,444,444,444,444,444,444,444,444,444,444,444,444,888};
static const uint16_t kTvbgExt616[] = {2636,888,444,444,444,444,444,888,444,888,1332,888,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,888,444,444,888,888,888,888,444,444,888,444,444,444,444,444,444,444,444,888,888,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444};
static const uint16_t kTvbgExt617[] = {277,805,250,805,250,805,250,805,250,1859,250,1859,250,1859,250,805,250,805,250,805,250,805,250,805,250,34651,277,805,250,805,250,805,250,1859,250,805,250,805,250,805,250,1859,250,1859,250,1859,250,1859,250,1859,250};
static const uint16_t kTvbgExt618[] = {8993,4497,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,552,579,1657,579,1657,579,552,579,1657,579,552,579,552,579,552,579,1657,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,1657,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,41337,8993,2235,579};
static const uint16_t kTvbgExt619[] = {8993,4497,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,552,579,1657,579,1657,579,552,579,1657,579,552,579,552,579,552,579,1657,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,552,579,1657,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,41337,8993,2235,579};
static const uint16_t kTvbgExt620[] = {8993,4497,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,552,579,1657,579,1657,579,552,579,1657,579,552,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,41337,8993,2235,579};
static const uint16_t kTvbgExt621[] = {8993,4497,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,552,579,552,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,1657,579,1657,579,552,579,552,579,552,579,552,579,1657,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt622[] = {8993,4497,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,552,579,1657,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt623[] = {8993,4497,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,1657,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,552,579,552,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,1657,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt624[] = {8993,4497,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,552,579,552,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,1657,579,1657,579,552,579,552,579,552,579,1657,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt625[] = {8993,4497,579,1657,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,45781,8993,2235,579};
static const uint16_t kTvbgExt626[] = {5732,2893,3787,5680,1893};
static const uint16_t kTvbgExt627[] = {5732,2893,3787,7547,1893};
static const uint16_t kTvbgExt628[] = {2687,868,420,448,420,448,420,923,420,896,868,448,420,448,420,448,420,448,420,448,420,448,420,448,420,448,420,448,420,448,420,448,420,448,420,448,420,448,420,448,420,448,868,448,420,923,420,448,420};
static const uint16_t kTvbgExt629[] = {2687,868,420,448,420,448,420,923,420,896,868,448,420,448,420,448,420,448,420,448,420,448,420,448,420,448,420,448,420,448,420,448,420,448,868,923,420,448,420,448,420,448,420,448,420,448,420,448,420};
static const uint16_t kTvbgExt630[] = {4628,4497,552,605,552,605,552,605,552,1709,552,1709,552,605,552,605,552,605,552,605,552,605,552,605,552,1709,552,1709,552,605,552,605,552,605,552,1709,552,1709,552,605,552,1709,552,605,552,605,552,605,552,605,552,605,552,605,552,1709,552,605,552,1709,552,1709,552,1709,552,1709,552,39996,4602,4497,631,1657,631};
static const uint16_t kTvbgExt631[] = {888,888,1776,888,888,888,888,888,888,888,888,1776,1776,888,888,1776,888,888,1776,1776,888};
static const uint16_t kTvbgExt632[] = {8996,4511,557,557,557,1672,557,557,557,1672,557,557,557,557,557,557,557,1672,557,1672,557,557,557,1672,557,557,557,1672,557,1672,557,1672,557,557,557,557,557,557,557,557,557,557,557,557,557,557,557,557,557,557,557,1672,557,1672,557,1672,557,1672,557,1672,557,1672,557,1672,557,1672,557};
static const uint16_t kTvbgExt633[] = {8996,4511,557,557,557,557,557,557,557,557,557,557,557,557,557,1672,557,557,557,1672,557,1672,557,1672,557,1672,557,1672,557,1672,557,1672,557,1672,557,557,557,557,557,557,557,557,557,557,557,557,557,557,557,557,557,1672,557,1672,557,1672,557,1672,557,1672,557,1672,557,1672,557,1672,557};
static const uint16_t kTvbgExt634[] = {2858,8573,2858,19978,2858,19978,2858,8573,2858,8573,2858,19978,2858,8573,2858,19978,2858,19978,2858,8573,2858};
static const uint16_t kTvbgExt635[] = {8993,4497,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,552,579,1657,579,552,579,1657,579,552,579,1657,579,552,579,1657,579,1657,579,552,579,552,579,1657,579,1657,579,552,579,552,579,552,579,552,579,1657,579,1657,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,42441,8993,2235,579};
static const uint16_t kTvbgExt636[] = {8993,4497,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,552,579,1657,579,1657,579,1657,579,552,579,552,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,1657,579,1657,579,552,579,40233,8993,2235,579};
static const uint16_t kTvbgExt637[] = {471,2031,471,4562,471,2031,471,2031,471,2031,471,2031,471,2031,471,4562,471,4562,471,4562,471,2031,471,4562,471};
static const uint16_t kTvbgExt638[] = {4628,4497,552,605,552,1709,552,1709,552,1709,552,1709,552,605,552,605,552,605,552,605,552,1709,552,1709,552,1709,552,1709,552,605,552,605,552,605,552,605,552,605,552,1709,552,1709,552,605,552,605,552,605,552,605,552,1709,552,1709,552,605,552,605,552,1709,552,1709,552,1709,552,1709,552,39996,4602,4497,631,1657,631};
static const uint16_t kTvbgExt639[] = {255,510,255,255,255,255,510,510,510,510,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,255,510,255,255,255,255,255,255,65535,255,510,255,255,255,255,510,510,510,510,255,255,255,255,255,255,255,255,255,255,255,255,510,510,255,255,255,255,255,255,510,255,255,255,255,255,255};
static const uint16_t kTvbgExt640[] = {511,5140,511,5140,511,537,511,4117,511,537,511,4117,511,5140,511,537,511,4117,511,5140,511,537,511,4117,511,5140,511,5140,511,537,511,4117,511,537,511,4117,511,5140,511,537,511,4117,511};
static const uint16_t kTvbgExt641[] = {7994,3997,500,526,500,526,500,526,500,1499,500,1499,500,526,500,1499,500,1499,500,3997,500,1499,500,1499,500,526,500,1499,500,526,500,526,500,526,500,526,500};
static const uint16_t kTvbgExt642[] = {8993,4497,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,1657,579,552,579,1657,579,1657,579,552,579,1657,579,552,579,1657,579,552,579,1657,579,552,579,552,579,1657,579,46885,8993,2235,579};
static const uint16_t kTvbgExt643[] = {8993,4497,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,552,579,552,579,1657,579,1657,579,552,579,1657,579,552,579,552,579,1657,579,46885,8993,2235,579};
static const uint16_t kTvbgExt644[] = {4497,4497,605,500,605,1604,605,1604,605,500,605,500,605,500,605,500,605,500,605,500,605,1604,605,1604,605,500,605,500,605,500,605,500,605,500,605,1604,605,1604,605,1604,605,1604,605,500,605,500,605,500,605,500,605,500,605,500,605,500,605,500,605,1604,605,1604,605,1604,605,1604,605,45991,4497,4497,605,500,605};
static const uint16_t kTvbgExt645[] = {4628,4497,552,605,552,605,552,605,552,1709,552,605,552,605,552,605,552,605,552,605,552,605,552,605,552,1709,552,605,552,605,552,605,552,605,552,1709,552,1709,552,1709,552,1709,552,605,552,605,552,605,552,605,552,605,552,605,552,605,552,605,552,1709,552,1709,552,1709,552,1709,552,39996,4602,4497,631,1657,631};
static const uint16_t kTvbgExt646[] = {8993,4497,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,552,579,552,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,1657,579,1657,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,41337,8993,2235,579};
static const uint16_t kTvbgExt647[] = {8993,4497,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,552,579,1657,579,552,579,552,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,1657,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt648[] = {8993,4497,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,552,579,1657,579,552,579,552,579,552,579,552,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,552,579,1657,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt649[] = {8993,4497,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,552,579,1657,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt650[] = {4628,4497,552,605,552,1709,552,605,552,1709,552,605,552,605,552,605,552,605,552,605,552,1709,552,605,552,1709,552,605,552,605,552,605,552,605,552,1709,552,1709,552,605,552,605,552,1709,552,605,552,605,552,605,552,605,552,605,552,1709,552,1709,552,605,552,1709,552,1709,552,1709,552,39996,4602,4497,631,1657,631};
static const uint16_t kTvbgExt651[] = {2603,2603,1210,1210,1210,2787,1210,1210,1210,2787,1210,1210,1210,2787,1210,2787,1210,1210,1210,2787,1210,2787,1210,1210,1210,1210,1210,1210,1210,2787,1210,2787,1210,2787,1210,40811,2603,2603,1210,1210,1210,2787,1210,1210,1210,2787,1210,1210,1210,2787,1210,2787,1210,1210,1210,1210,1210,1210,1210,1210,1210,1210,1210,1210,1210,1210,1210,1210,1210,1210,1210};
static const uint16_t kTvbgExt652[] = {2603,2603,1210,1210,1210,2787,1210,1210,1210,2787,1210,1210,1210,2787,1210,2787,1210,1210,1210,1210,1210,1210,1210,2787,1210,2787,1210,1210,1210,2787,1210,2787,1210,2787,1210,40811,2603,2603,1210,1210,1210,2787,1210,1210,1210,2787,1210,1210,1210,2787,1210,2787,1210,1210,1210,1210,1210,1210,1210,1210,1210,1210,1210,1210,1210,1210,1210,1210,1210,1210,1210};
static const uint16_t kTvbgExt653[] = {2603,2603,1210,1210,1210,2787,1210,1210,1210,2787,1210,1210,1210,2787,1210,2787,1210,1210,1210,2787,1210,2787,1210,1210,1210,1210,1210,1210,1210,2787,1210,1210,1210,2787,1210,42389,2603,2603,1210,1210,1210,2787,1210,1210,1210,2787,1210,1210,1210,2787,1210,2787,1210,1210,1210,1210,1210,1210,1210,1210,1210,1210,1210,1210,1210,1210,1210,1210,1210,1210,1210};
static const uint16_t kTvbgExt654[] = {8993,4497,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,1657,579,552,579,1657,579,552,579,552,579,552,579,1657,579,552,579,552,579,1657,579,552,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt655[] = {8993,4497,579,552,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,1657,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt656[] = {8993,4497,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,552,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,42441,8993,2235,579};
static const uint16_t kTvbgExt657[] = {8993,4497,579,552,579,552,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,552,579,1657,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,42441,8993,2235,579};
static const uint16_t kTvbgExt658[] = {868,894,868,894,1762,894,868,894,868,894,868,894,868,894,868,1788,1762,894,868,894,868,1788,868};
static const uint16_t kTvbgExt659[] = {8993,4497,579,552,579,1657,579,552,579,552,579,552,579,1657,579,552,579,552,579,1657,579,552,579,552,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,44650,8993,2235,579};
static const uint16_t kTvbgExt660[] = {7994,3997,500,1499,500,1499,500,526,500,1499,500,1499,500,526,500,526,500,526,500,3997,500,1499,500,1499,500,1499,500,1499,500,1499,500,526,500,526,500,526,500};
static const uint16_t kTvbgExt661[] = {8993,4497,605,500,605,1604,605,500,605,1604,605,1604,605,500,605,500,605,500,605,1604,605,500,605,500,605,500,605,500,605,1604,605,500,605,1604,605,500,605,500,605,1604,605,1604,605,1604,605,500,605,1604,605,1604,605,1604,605,1604,605,500,605,1604,605,500,605,1604,605,500,605,500,605,500,605,500,605,1604,605,500,605,1604,605,500,605,1604,605,1604,605,1604,605,1604,605,23009,8993,4497,605};
static const uint16_t kTvbgExt662[] = {8993,4497,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt663[] = {8993,4497,579,1657,579,1657,579,552,579,1657,579,552,579,552,579,1657,579,552,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,552,579,1657,579,552,579,552,579,552,579,1657,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt664[] = {3494,3494,856,2552,856,2552,856,856,856,2552,856,2552,856,856,856,856,856,2552,856,2552,856,2552,856,856,856,856,856,856,856,2552,856,856,856,856,856,2552,856,2552,856,856,856,856,856,856,856,2552,856};
static const uint16_t kTvbgExt665[] = {3494,3494,856,2552,856,2552,856,856,856,2552,856,2552,856,2552,856,2552,856,2552,856,856,856,856,856,856,856,856,856,856,856,2552,856,856,856,856,856,856,856,856,856,856,856,2552,856,2552,856,2552,856};
static const uint16_t kTvbgExt666[] = {8993,4497,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,552,579,1657,579,1657,579,552,579,1657,579,552,579,1657,579,552,579,1657,579,552,579,552,579,1657,579,552,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt667[] = {8993,4497,605,1604,605,1604,605,500,605,500,605,500,605,500,605,500,605,1604,605,500,605,500,605,500,605,1604,605,1604,605,1604,605,1604,605,500,605,500,605,500,605,500,605,500,605,1604,605,500,605,500,605,500,605,1604,605,1604,605,1604,605,1604,605,500,605,1604,605,1604,605,1604,605};
static const uint16_t kTvbgExt668[] = {477,5093,477,5093,477,502,477,4090,477,502,477,4090,477,5093,477,502,477,4090,477,5093,477,502,477,4090,477,5093,477,5093,477,502,477,65535,477,5093,477,5093,477,502,477,4090,477,502,477,4090,477,5093,477,502,477,4090,477,5093,477,502,477,4090,477,5093,477,5093,477,502,477};
static const uint16_t kTvbgExt669[] = {8993,4497,579,552,579,552,579,552,579,552,579,1657,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,552,579,1657,579,1657,579,552,579,552,579,552,579,1657,579,552,579,1657,579,552,579,552,579,40233,8993,2235,579};
static const uint16_t kTvbgExt670[] = {8993,4497,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,552,579,1657,579,552,579,552,579,1657,579,552,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt671[] = {8993,4497,579,1657,579,1657,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,552,579,1657,579,1657,579,1657,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,41337,8993,2235,579};
static const uint16_t kTvbgExt672[] = {8993,4497,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,552,579,1657,579,552,579,552,579,552,579,552,579,1657,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,41337,8993,2235,579};
static const uint16_t kTvbgExt673[] = {8993,4497,579,552,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,1657,579,41337,8993,2235,579};
static const uint16_t kTvbgExt674[] = {250,805,250,1803,250,805,250,1803,250,805,250,805,250,805,250,805,250,805,250,1803,250,805,250,805,250,1803,250,805,250,805,250,45000,250,805,250,1803,250,805,250,1803,250,805,250,1803,250,1803,250,1803,250,1803,250,805,250,1803,250,1803,250,805,250,1803,250,1803,250};
static const uint16_t kTvbgExt675[] = {8993,4497,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,552,579,1657,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt676[] = {8993,4497,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,1657,579,552,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt677[] = {8099,4497,526,605,526,1709,526,1709,526,605,526,605,526,1709,526,1709,526,1709,526,4444,526,605,526,1709,526,1709,526,1709,526,605,526,605,526,605,526,605,526};
static const uint16_t kTvbgExt678[] = {8993,4497,579,552,579,552,579,552,579,552,579,1657,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,552,579,1657,579,552,579,1657,579,552,579,552,579,552,579,552,579,1657,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt679[] = {8993,4497,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,552,579,1657,579,1657,579,552,579,552,579,552,579,1657,579,552,579,1657,579,552,579,552,579,40233,8993,2235,579};
static const uint16_t kTvbgExt680[] = {888,888,1776,888,888,888,888,888,888,888,888,1776,1776,888,888,1776,888,888,888,888,1776};
static const uint16_t kTvbgExt681[] = {815,841,1657,841,815,841,815,841,815,841,815,1709,1657,841,815,1709,815,841,1657,1709,815};
static const uint16_t kTvbgExt682[] = {868,894,868,894,1762,894,868,1788,1762,1788,1762,894,868,894,868,894,868,1788,1762};
static const uint16_t kTvbgExt683[] = {7994,3997,500,526,500,526,500,1499,500,526,500,526,500,526,500,1499,500,1499,500,3997,500,1499,500,526,500,1499,500,526,500,526,500,526,500,526,500,526,500};
static const uint16_t kTvbgExt684[] = {8993,4497,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,552,579,1657,579,1657,579,552,579,552,579,552,579,552,579,1657,579,1657,579,552,579,552,579,1657,579,1657,579,1657,579,41337,8993,2235,579};
static const uint16_t kTvbgExt685[] = {8993,4497,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,552,579,552,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt686[] = {8993,4497,579,1657,579,552,579,552,579,552,579,552,579,1657,579,1657,579,552,579,552,579,552,579,1657,579,552,579,552,579,1657,579,1657,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,42441,8993,2235,579};
static const uint16_t kTvbgExt687[] = {8993,4497,605,500,605,1604,605,500,605,1604,605,500,605,1604,605,500,605,500,605,1604,605,500,605,500,605,500,605,500,605,1604,605,500,605,1604,605,500,605,1604,605,500,605,1604,605,1604,605,500,605,1604,605,1604,605,1604,605,1604,605,500,605,500,605,1604,605,1604,605,1604,605,500,605,500,605,500,605,1604,605,1604,605,500,605,500,605,500,605,1604,605,1604,605,1604,605,23009,8993,4497,605};
static const uint16_t kTvbgExt688[] = {8993,4497,579,552,579,1657,579,1657,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,552,579,1657,579,552,579,1657,579,1657,579,552,579,1657,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt689[] = {19994,4106,536,1982,536,1982,536,1982,536,1982,536,982,536,982,536,1982,536,1982,536,1982,536,982,536,1982,536,1982,536,982,536,982,536,982,536,982,536,1982,536,1982,536,982,536,982,536,982,536,1982,536,982,536,982,1000,8194,4302,4695,536,1982,536,1982,536,1982,536,1982,536,982,536,982,536,1982,536,1982,536,1982,536,982,536,1982,536,1982,536,982,536,982,536,982,536,982,536,1982,536,1982,536,982,536,982,536,982,536,1982,536,982,536,982,1000};
static const uint16_t kTvbgExt690[] = {19994,4106,536,1982,536,1982,536,1982,536,1982,536,982,536,982,536,1982,536,1982,536,1982,536,982,536,1982,536,982,536,982,536,982,536,982,536,982,536,1982,536,1982,536,982,536,982,536,982,536,1982,536,982,536,1982,1000,8194,4302,4695,536,1982,536,1982,536,1982,536,1982,536,982,536,982,536,1982,536,1982,536,1982,536,982,536,1982,536,982,536,982,536,982,536,982,536,982,536,1982,536,1982,536,982,536,982,536,982,536,1982,536,982,536,1982,1000};
static const uint16_t kTvbgExt691[] = {8993,4497,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,1657,579,552,579,1657,579,552,579,1657,579,552,579,552,579,1657,579,552,579,1657,579,552,579,1657,579,552,579,1657,579,1657,579,552,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt692[] = {8993,4497,579,552,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,552,579,552,579,552,579,1657,579,552,579,1657,579,552,579,552,579,552,579,552,579,1657,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,46885,8993,2235,579};
static const uint16_t kTvbgExt693[] = {868,894,868,894,868,894,1762,1788,868,894,868,894,1762,894,868,1788,868,894,1762,894,868};
static const uint16_t kTvbgExt694[] = {1762,1788,868,894,1762,1788,868,894,868,894,1762,894,868,1788,1762,894,868,894,868};
static const uint16_t kTvbgExt695[] = {3366,1683,421,421,421,421,421,1262,421,421,421,1262,421,421,421,1262,421,421,421,421,421,1262,421,421,421,421,421,1262,421,1262,421,421,421,421,421,421,421,421,421,421,421,421,421,421,421,1262,421,421,421,421,421,421,421,421,421,1262,421,421,421,1262,421,421,421,421,421,421,421,421,421,421,421,421,421,421,421,421,421,421,421,421,421,421,421,421,421,421,421,1262,421,421,421,1262,421,1262,421,421,421,421,421};
static const uint16_t kTvbgExt696[] = {8993,4497,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,552,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt697[] = {8993,4497,605,500,605,1604,605,500,605,1604,605,1604,605,500,605,500,605,500,605,1604,605,500,605,500,605,500,605,500,605,1604,605,500,605,1604,605,500,605,500,605,1604,605,1604,605,1604,605,500,605,1604,605,1604,605,1604,605,1604,605,500,605,500,605,1604,605,1604,605,1604,605,500,605,500,605,500,605,1604,605,1604,605,500,605,500,605,500,605,1604,605,1604,605,1604,605,23009,8993,4497,605};
static const uint16_t kTvbgExt698[] = {4497,4497,552,1683,552,579,552,1683,552,1683,552,579,552,579,552,579,552,579,552,1683,552,579,552,1683,552,1683,552,579,552,579,552,579,552,579,552,1683,552,1683,552,579,552,1683,552,579,552,579,552,579,552,579,552,579,552,579,552,1683,552,579,552,1683,552,1683,552,1683,552,1683,552,43993,4497,4497,552,579,552};
static const uint16_t kTvbgExt699[] = {8996,4511,557,1672,557,1672,557,557,557,557,557,557,557,557,557,557,557,1672,557,557,557,557,557,1672,557,1672,557,1672,557,1672,557,1672,557,557,557,1672,557,557,557,557,557,557,557,1672,557,557,557,557,557,557,557,557,557,1672,557,1672,557,1672,557,557,557,1672,557,1672,557,1672,557};
static const uint16_t kTvbgExt700[] = {3392,1604,473,342,473,342,473,1210,473,342,473,1210,473,342,473,342,473,342,473,1210,473,1210,473,342,473,342,473,342,473,1210,473,1210,473,342,473,342,473,342,473,342,473,342,473,342,473,342,473,342,473,342,473,342,473,342,473,1210,473,342,473,342,473,342,473,342,473,1210,473,342,473,342,473,1210,473,342,473,342,473,342,473,342,473,1210,473,342,473,1210,473,342,473,342,473,342,473,342,473,342,473,342,473};
static const uint16_t kTvbgExt701[] = {3392,1604,473,342,473,342,473,1210,473,342,473,1210,473,342,473,342,473,342,473,1210,473,1210,473,342,473,342,473,342,473,1210,473,1210,473,342,473,342,473,342,473,342,473,342,473,342,473,342,473,342,473,342,473,342,473,342,473,1210,473,342,473,342,473,342,473,342,473,1210,473,342,473,342,473,1210,473,342,473,342,473,342,473,342,473,1210,473,1210,473,342,473,342,473,342,473,342,473,342,473,342,473,342,473};
static const uint16_t kTvbgExt702[] = {3392,1604,473,342,473,342,473,1210,473,342,473,1210,473,342,473,342,473,342,473,1210,473,1210,473,342,473,342,473,342,473,1210,473,1210,473,342,473,342,473,342,473,342,473,342,473,342,473,342,473,342,473,342,473,342,473,342,473,1210,473,342,473,342,473,342,473,342,473,1210,473,342,473,342,473,1210,473,342,473,342,473,342,473,342,473,1210,473,342,473,342,473,342,473,342,473,342,473,342,473,342,473,342,473};
static const uint16_t kTvbgExt703[] = {8993,4497,579,552,579,1657,579,552,579,1657,579,552,579,552,579,552,579,1657,579,1657,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,552,579,1657,579,552,579,1657,579,1657,579,552,579,552,579,552,579,1657,579,552,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt704[] = {4628,4497,552,605,552,1709,552,1709,552,605,552,605,552,605,552,605,552,605,552,605,552,1709,552,1709,552,605,552,605,552,605,552,605,552,605,552,1709,552,1709,552,1709,552,1709,552,605,552,605,552,605,552,605,552,605,552,605,552,605,552,605,552,1709,552,1709,552,1709,552,1709,552,39996,4602,4497,631,1657,631};
static const uint16_t kTvbgExt705[] = {8993,4497,579,552,579,552,579,552,579,1657,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,552,579,1657,579,552,579,552,579,552,579,552,579,1657,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt706[] = {8993,4497,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,552,579,552,579,1657,579,552,579,1657,579,552,579,552,579,552,579,1657,579,1657,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,41337,8993,2235,579};
static const uint16_t kTvbgExt707[] = {3797,3708,1001,883,1001,883,1001,883,1001,883,1001,883,1001,883,1001,883,1001,883,1001,883,1001,883,1001,2767,1001,2767,1001,2767,1001,2767,1001,2767,1001,2767,1001,2767,1001,2767,1001,2767,1001,2767,1001,2767,1001,883,1001};
static const uint16_t kTvbgExt708[] = {8993,4497,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,1657,579,552,579,1657,579,552,579,552,579,1657,579,1657,579,1657,579,552,579,1657,579,552,579,1657,579,42441,8993,2235,579};
static const uint16_t kTvbgExt709[] = {511,537,511,4117,511,5140,511,537,511,4117,511,537,511,4117,511,5140,511,537,511,4117,511,5140,511,537,511,4117,511,5140,511,5140,511,537,511,4117,511,537,511,4117,511,5140,511,537,511,4117,511};
static const uint16_t kTvbgExt710[] = {8993,4497,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,42441,8993,2235,579};
static const uint16_t kTvbgExt711[] = {3513,3594,892,838,892,2648,892,2648,892,838,892,2648,892,838,892,838,892,2648,892,838,892,2648,892,838,892,838,892,2648,892,838,892,838,892,2648,892,838,892,2648,892,2648,892,838,892,2648,892,838,892,2648,892,2648,892};
static const uint16_t kTvbgExt712[] = {2663,860,472,860,472,444,472,444,1332,1304,444,444,888,888,444,444,888,444,444,444,444,888,444,444,444,444,444,444,888,444,444,888,444,444,444};
static const uint16_t kTvbgExt713[] = {526,1578,526,1578,526,1578,526,526,526,526,526,526,526,1578,526,526,526,1578,526,1578,526,526,526,1578,526,526,526,526,526,526,526,526,526};
static const uint16_t kTvbgExt714[] = {8993,4497,579,552,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt715[] = {8993,4497,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,552,579,40233,8993,2235,579};
static const uint16_t kTvbgExt716[] = {4511,4511,557,557,557,557,557,557,557,557,557,557,557,557,557,557,557,1698,557,557,557,557,557,557,557,557,557,557,557,557,557,557,557,1698,557,1698,557,1698,557,557,557,557,557,1698,557,557,557,557,557,557,557,557,557,557,557,1698,557,1698,557,557,557,1698,557,1698,557,1698,557,60000,4511,4511,557,1698,557};
static const uint16_t kTvbgExt717[] = {8993,4497,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,1657,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,552,579,1657,579,1657,579,1657,579,41337,8993,2235,579};
static const uint16_t kTvbgExt718[] = {8993,4497,605,1604,605,1604,605,500,605,500,605,500,605,500,605,500,605,1604,605,1604,605,500,605,1604,605,500,605,1604,605,500,605,1604,605,500,605,1604,605,500,605,500,605,500,605,1604,605,500,605,500,605,1604,605,500,605,1604,605,1604,605,1604,605,500,605,1604,605,1604,605,500,605};
static const uint16_t kTvbgExt719[] = {8993,4497,579,552,579,1657,579,1657,579,552,579,552,579,552,579,552,579,1657,579,1657,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,552,579,1657,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,43546,8993,2235,579};
static const uint16_t kTvbgExt720[] = {8993,4497,605,500,605,1604,605,1604,605,1604,605,1604,605,500,605,500,605,500,605,1604,605,500,605,500,605,500,605,500,605,1604,605,500,605,500,605,500,605,500,605,1604,605,1604,605,1604,605,500,605,1604,605,1604,605,1604,605,1604,605,500,605,500,605,1604,605,1604,605,1604,605,500,605,500,605,500,605,1604,605,1604,605,500,605,500,605,500,605,1604,605,1604,605,1604,605,23009,8993,4497,605};
static const uint16_t kTvbgExt721[] = {8993,4497,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt722[] = {8993,4497,579,1657,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,40233,8993,2235,579};
static const uint16_t kTvbgExt723[] = {8993,4497,579,552,579,1657,579,1657,579,552,579,552,579,552,579,552,579,1657,579,552,579,552,579,1657,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,41337,8993,2235,579};
static const uint16_t kTvbgExt724[] = {3971,3971,500,1998,500,1998,500,1998,500,999,500,999,500,999,500,1998,500,999,500,1998,500,999,500,1998,500,999,500,999,500,999,500,999,500,1998,500,1998,500,1998,500,999,500,1998,500,999,500,1998,500,999,500,1998,500};
static const uint16_t kTvbgExt725[] = {8993,4497,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,1657,579,552,579,1657,579,552,579,552,579,552,579,552,579,1657,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,1657,579,41337,8993,2235,579};
static const uint16_t kTvbgExt726[] = {8993,4497,579,552,579,1657,579,1657,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,552,579,1657,579,1657,579,1657,579,1657,579,1657,579,552,579,40233,8993,2235,579};
static const uint16_t kTvbgExt727[] = {868,894,868,894,1762,1788,868,894,868,894,868,894,1762,894,868,1788,868,894,1762,894,868};
static const uint16_t kTvbgExt728[] = {8993,4497,579,552,579,552,579,1657,579,552,579,552,579,552,579,552,579,552,579,552,579,1657,579,552,579,1657,579,1657,579,1657,579,552,579,1657,579,552,579,552,579,1657,579,1657,579,1657,579,552,579,552,579,552,579,1657,579,1657,579,552,579,552,579,552,579,1657,579,1657,579,1657,579,42441,8993,2235,579};
static const uint16_t kTvbgExt729[] = {9003,4528,571,553,571,553,571,553,571,1670,571,553,571,553,571,553,571,553,571,553,571,553,571,553,571,553,571,553,571,1670,571,1670,571,1670,571,553,571,1670,571,1670,571,1670,571,1670,571,1670,571,1670,571,1670,571,1670,571,1670,571,553,571,553,571,1670,571,1670,571,553,571,553,571,553,571,553,571,1670,571,1670,571,553,571,553,571,1670,571,1670,571,1670,571,1670,571};
static const uint16_t kTvbgExt730[] = {2740,860,482,420,482,420,482,420,482,420,482,420,482,420,482,420,482,420,482,420,482,420,482,420,482,420,482,420,482,420,482,420,482,420,482,420,482,420,482,420,482,420,482,420,482,420,482,420,482,420,482,420,482,420,482,420,482,420,482,420,482,420,482,420,482,420,482,420,482,420,482,420,482,420,482,420};
static const uint16_t kTvbgExt731[] = {8853,4526,533,589,533,1713,533,1713,533,589,533,589,533,589,533,589,533,1713,533,1713,533,1713,533,589,533,1713,533,589,533,1713,533,1713,533,589,533,589,533,1713,533,589,533,589,533,1713,533,589,533,589,533,589,533,1713,533,589,533,1713,533,1713,533,589,533,1713,533,1713,533,1713,531};
static const uint16_t kTvbgExt732[] = {9093,4415,668,438,668,438,668,438,668,1554,668,438,668,438,668,438,668,438,668,438,668,438,668,438,668,438,668,438,668,1554,668,1554,668,1554,668,438,668,1554,668,1554,668,1554,668,1554,668,1554,668,1554,668,1554,668,1554,668,1554,668,438,668,438,668,1554,668,1554,668,438,668,438,668,438,668,438,668,1554,668,1554,668,438,668,438,668,1554,668,1554,668,1554,668,1554,681};
static const uint16_t kTvbgExt733[] = {289,1803,289,1803,289,758,289,758,289,758,289,1803,289,758,289,1803,289,1803,289,758,289,758,289,758,289,1803,289,1803,289,758,290};
static const uint16_t kTvbgExt734[] = {8975,4523,565,559,565,559,565,559,565,559,565,559,565,559,565,559,565,559,565,1685,565,1685,565,1685,565,1685,565,1685,565,1685,565,1685,565,1685,565,559,565,559,565,559,565,1685,565,1685,565,559,565,1685,565,559,565,1685,565,1685,565,1685,565,559,565,559,565,1685,565,559,565,1685,561};
static const uint16_t kTvbgExt735[] = {8960,4515,551,572,551,1694,551,572,551,572,551,572,551,572,551,572,551,572,551,1694,551,572,551,1694,551,1694,551,1694,551,1694,551,1694,551,1694,551,1694,551,1694,551,572,551,1694,551,1694,551,572,551,1694,551,572,551,572,551,572,551,1694,551,572,551,572,551,1694,551,572,551,1694,552};
static const uint16_t kTvbgExt736[] = {9029,4403,628,1609,628,1609,628,1609,628,1609,628,1609,628,1609,628,1609,628,490,628,490,628,490,628,490,628,490,628,490,628,490,628,490,628,490,628,490,628,490,628,490,628,490,628,1609,628,1609,628,1609,628,1609,628,1609,628,1609,628,490,628,490,628,490,628,490,628,490,628,490,628,490,628,490,628,1609,628,1609,628,1609,628,1609,628,1609,628,1609,628,1609,628,1609,628};
static const uint16_t kTvbgExt737[] = {9045,4441,597,526,597,526,597,526,597,526,597,526,597,526,597,526,597,1650,597,1650,597,1650,597,526,597,1650,597,1650,597,1650,597,1650,597,526,597,1650,597,1650,597,526,597,526,597,1650,597,526,597,526,597,526,597,526,597,526,597,1650,597,1650,597,526,597,1650,597,1650,597,1650,598};
static const uint16_t kTvbgExt738[] = {9102,4419,628,1623,628,500,628,500,628,1623,628,500,628,500,628,500,628,1623,628,500,628,1623,628,1623,628,500,628,1623,628,1623,628,1623,628,500,628,1623,628,1623,628,500,628,500,628,1623,628,500,628,500,628,500,628,500,628,500,628,1623,628,1623,628,500,628,1623,628,1623,628,1623,628};
static const uint16_t kTvbgExt739[] = {9242,4461,649,1625,649,487,649,487,649,1625,649,487,649,487,649,487,649,1625,649,1625,649,1625,649,1625,649,487,649,1625,649,1625,649,1625,649,487,649,1625,649,1625,649,487,649,487,649,1625,649,487,649,487,649,487,649,487,649,487,649,1625,649,1625,649,487,649,1625,649,1625,649,1625,647};
static const uint16_t kTvbgExt740[] = {8960,4200,560,1680,560,560,560,560,560,1680,560,560,560,560,560,560,560,1680,560,1680,560,1680,560,1680,560,560,560,1680,560,1680,560,1680,560,560,560,1680,560,1680,560,560,560,560,560,1680,560,560,560,560,560,560,560,560,560,560,560,1680,560,1680,560,560,560,1680,560,1680,560,1680,560};
static const uint16_t kTvbgExt741[] = {8969,4518,512,1735,512,611,512,611,512,1735,512,611,512,611,512,611,512,1735,512,1735,512,1735,512,1735,512,611,512,1735,512,1735,512,1735,512,611,512,1735,512,1735,512,611,512,611,512,1735,512,611,512,611,512,611,512,611,512,611,512,1735,512,1735,512,611,512,1735,512,1735,512,1735,512};
static const uint16_t kTvbgExt742[] = {938,847,938,847,938,847,938,847,938,847,938,847,938,847,938,847,938,847,938,847,938,847,938,847,938,847};
static const uint16_t kTvbgExt743[] = {8979,4544,499,621,499,621,499,621,499,621,499,621,499,621,499,621,499,621,499,1728,499,621,499,1728,499,1728,499,1728,499,1728,499,621,499,1728,499,1728,499,621,499,621,499,621,499,621,499,621,499,621,499,621,499,621,499,1728,499,1728,499,1728,499,1728,499,1728,499,1728,499,1728,502};
static const uint16_t kTvbgExt744[] = {889,889,889,889,889,889,889,889,889,889,889,889,889,889,889,889,889,889,889,889,889,889,889,889,889,889};
static const uint16_t kTvbgExt745[] = {9087,4424,629,495,629,1617,629,1617,629,495,629,495,629,495,629,495,629,1617,629,1617,629,1617,629,495,629,1617,629,495,629,1617,629,1617,629,495,629,495,629,1617,629,495,629,495,629,1617,629,495,629,495,629,495,629,1617,629,495,629,1617,629,1617,629,495,629,1617,629,1617,629,1617,632};
static const uint16_t kTvbgExt746[] = {8940,4269,608,439,608,439,608,439,608,439,608,439,608,439,608,439,608,439,608,1545,608,439,608,1545,608,1545,608,1545,608,1545,608,1545,608,1545,608,439,608,1545,608,439,608,1545,608,439,608,439,608,439,608,439,608,1545,608,439,608,1545,608,439,608,1545,608,1545,608,1545,608,1545,610};
static const uint16_t kTvbgExt747[] = {8057,4071,479,531,479,531,479,1534,479,1534,479,531,479,1534,479,531,479,1534,479,1534,479,531,479,1534,479,1534,479,531,479,531,479,531,479,531,479,531,479,1534,479,531,479,531,479,1534,479,1534,479,1534,479,1534,491};
static const uint16_t kTvbgExt748[] = {2666,1378,260,279,260,741,260,279,260,279,260,279,260,279,260,741,260,279,260,279,260,279,260,279,260,279,260,279,260,279,260,279,260,741,260,741,251};
static const uint16_t kTvbgExt749[] = {3447,3315,896,789,896,2474,896,2474,896,789,896,2474,896,789,896,789,896,2474,896,789,896,2474,896,789,896,789,896,2474,896,789,896,789,896,2474,896,789,896,2474,896,2474,896,789,896,2474,896,789,896,2474,896,2474,897};
static const uint16_t kTvbgExt750[] = {9018,4462,585,537,585,537,585,1660,585,537,585,537,585,537,585,537,585,537,585,1660,585,1660,585,537,585,1660,585,1660,585,1660,585,1660,585,1660,585,1660,585,537,585,537,585,537,585,537,585,537,585,537,585,537,585,537,585,1660,585,1660,585,1660,585,1660,585,1660,585,1660,585,1660,586};
static const uint16_t kTvbgExt751[] = {9078,4437,615,1631,615,515,615,515,615,1631,615,1631,615,1631,620};
static const uint16_t kTvbgExt752[] = {8971,4512,546,1690,546,572,546,572,546,572,546,572,546,572,546,572,546,572,546,572,546,572,546,1690,546,572,546,572,546,572,546,572,546,572,546,572,546,572,546,572,546,572,546,572,546,572,546,572,546,572,546,1690,546,1690,546,1690,546,1690,546,1690,546,1690,546,1690,546,1690,546};
static const uint16_t kTvbgExt753[] = {8853,4513,558,1681,558,559,558,1681,558,559,558,559,558,559,558,559,558,1681,558,559,558,1681,558,1681,558,559,558,1681,558,1681,558,1681,558,559,558,1681,558,1681,558,1681,558,559,558,559,558,1681,558,559,558,559,558,559,558,559,558,559,558,1681,558,1681,558,559,558,1681,558,1681,556};
static const uint16_t kTvbgExt754[] = {9110,4377,642,469,642,469,642,1615,642,469,642,469,642,469,642,469,642,469,642,1615,642,1615,642,469,642,1615,642,1615,642,1615,642,1615,642,1615,642,469,642,469,642,469,642,1615,642,469,642,469,642,469,642,469,642,1615,642,1615,642,1615,642,469,642,1615,642,1615,642,1615,642,1615,620};
static const uint16_t kTvbgExt755[] = {900,900,900,900,900,900,900,900,900,900,900,900,900,900,900,900,900,900,900,900,900,900,900,900,900,900};
static const uint16_t kTvbgExt756[] = {9034,4419,561,2178,561,4419,561,2178,561,4419,561,2178,561,2178,561,2178,561,2178,561,2178,561,2178,561,2178,561,2178,561,2178,561,4419,561,4419,561,2178,561};
static const uint16_t kTvbgExt757[] = {8484,4164,590,485,590,485,590,1546,590,485,590,1546,590,485,590,485,590,485,590,485,590,1546,590,1546,590,485,590,1546,590,485,590,485,590,485,590};
static const uint16_t kTvbgExt758[] = {9024,4472,592,1638,592,532,592,532,592,532,592,1638,592,1638,592,532,592,532,592,532,592,1638,592,1638,592,1638,592,532,592,532,592,1638,592,1638,592,1638,592,1638,592,532,592,1638,592,1638,592,532,592,1638,592,532,592,532,592,532,592,1638,592,532,592,532,592,1638,592,532,592,1638,590};
static const uint16_t kTvbgExt759[] = {8484,4164,590,1546,590,485,590,1546,590,485,590,1546,590,485,590,485,590,485,590,1546,590,485,590,1546,590,485,590,1546,590,485,590,485,590,485,590};
static const uint16_t kTvbgExt760[] = {3400,1676,430,372,430,372,430,1242,430,372,430,1242,430,372,430,1242,430,372,430,372,430,1242,430,372,430,372,430,1242,430,1242,430,372,430,372,430,372,430,372,430,372,430,372,430,1242,430,372,430,1242,430,372,430,372,430,1242,430,372,430,372,430,1242,430,1242,430,372,430,372,430,372,430,372,430,372,430,1242,430,372,430,372,430,372,430,372,430,372,430,1242,430,372,430,1242,430,372,430,1242,430,1242,430,372,430};
static const uint16_t kTvbgExt761[] = {561,489,561,1543,561,489,561,489,561,489,561,1543,561,489,561,489,561,489,561,489,561,489,561,1543,561,1543,561,489,561,489,561};
static const uint16_t kTvbgExt762[] = {347,704,347,1773,347,704,347,704,347,704,347,1773,347,704,347,704,347,704,347,704,347,704,347,1773,347,1773,347,704,347,704,354};
static const uint16_t kTvbgExt763[] = {8979,4524,513,611,513,611,513,611,513,611,513,611,513,611,513,611,513,1737,513,1737,513,1737,513,611,513,611,513,611,513,1737,513,1737,513,611,513,1737,513,1737,513,1737,513,1737,513,611,513,611,513,611,513,611,513,611,513,611,513,611,513,611,513,1737,513,1737,513,1737,513,1737,513};
static const uint16_t kTvbgExt764[] = {9019,4474,590,532,590,532,590,532,590,532,590,532,590,1656,590,1656,590,532,590,1656,590,532,590,532,590,532,590,532,590,1656,590,1656,590,1656,590,1656,590,1656,590,532,590,532,590,1656,590,532,590,1656,590,1656,590,1656,590,1656,590,532,590,532,590,532,590,532,590,532,590,532,590,532,590,532,590,1656,590,1656,590,1656,590,1656,590,1656,590,1656,590,1656,590,1656,578};
static const uint16_t kTvbgExt765[] = {501,6077,501,2711,501,2711,501,2711,501,2711,501,1650,501,2711,501,2711,501,2711,501,2711,501,2711,501,2711,501,2711,501,2711,501,2711,501,2711,501,2711,501};
static const uint16_t kTvbgExt766[] = {501,6077,501,1650,501,2711,501,2711,501,1650,501,1650,501,1650,501,2711,501,2711,501,2711,501,2711,501,2711,501,2711,501,2711,501,2711,501,2711,501,2711,501};
static const uint16_t kTvbgExt767[] = {197,7372,197,4834,197,7372,197,4834,197,7372,197,4834,197,7372,197,7372,197,7372,197,7372,197,4834,197};
static const uint16_t kTvbgExt768[] = {907,776,907,776,907,776,907,776,907,776,907,776,907,776,907,776,907,776,907,776,907,776,907,776,907,776};
static const uint16_t kTvbgExt769[] = {4643,4408,644,486,644,1619,644,1619,644,486,644,1619,644,486,644,486,644,486,644,486,644,1619,644,1619,644,486,644,1619,644,486,644,486,644,486,644,1619,644,1619,644,1619,644,1619,644,486,644,486,644,486,644,486,644,486,644,486,644,486,644,486,644,1619,644,1619,644,1619,644,1619,625};
static const uint16_t kTvbgExt770[] = {2564,917,386,472,386,472,386,472,386,472,386,472,386,472,386,472,386,472,386,472,386,472,386,472,386,472,386,472,386,472,386,472,386,472,386,472,386,472,386,472,386,472,386,472,386,472,386,472,386,472,386,472,386,472,386,472,386,472,386,472};
static const uint16_t kTvbgExt771[] = {9103,4429,621,500,621,500,621,500,621,500,621,500,621,1634,621,500,621,500,621,1634,621,1634,621,1634,621,1634,621,1634,621,500,621,1634,621,1634,621,1634,621,1634,621,1634,621,1634,621,500,621,500,621,500,621,500,621,500,621,500,621,500,621,500,621,1634,621,1634,621,1634,621,1634,617};
static const uint16_t kTvbgExt772[] = {550,4505,550,4505,550,1976,550,4505,550,1976,550,1976,550,1976,550,4505,550,4505,550,4505,550,1976,550,4505,551};
static const uint16_t kTvbgExt773[] = {417,278,167,278,167,278,167,444,167,278,167,278,167,444,167,278,167,278,167,278,167,278,167,278,167,278,167,278,167,278,167,278,167,278,167,278,167,278,167,444,167,278,167,278,167,444,167,444,167,278,167,278,167,278,167,278,167,278,167,444,167,444,167,278,167,278,167};
static const uint16_t kTvbgExt774[] = {8984,4529,566,558,566,1686,566,1686,566,558,566,558,566,558,566,558,566,1686,566,1686,566,1686,566,558,566,1686,566,558,566,558,566,1686,566,558,566,558,566,558,566,1686,566,558,566,1686,566,558,566,558,566,558,566,1686,566,1686,566,558,566,1686,566,558,566,1686,566,1686,566,1686,566};
static const uint16_t kTvbgExt775[] = {417,278,167,278,167,278,167,278,167,278,167,444,167,444,167,278,167,444,167,278,167,444,167,278,167,444,167,278,167,278,167,278,167,278,167,278,167,278,167,278,167,278,167,444,167,278,167,278,167,278,167,278,167,278,167,278,167,278,167,444,167,444,167,278,167,278,167};
static const uint16_t kTvbgExt776[] = {4157,3855,674,1825,674,1825,674,1825,674,1825,674,822,674,822,674,1825,674,822,674,1825,674,822,674,1825,674,822,674,822,674,822,674,822,674,822,674,1825,674,1825,674,822,674,1825,674,822,674,1825,674,822,674,1825,672};
static const uint16_t kTvbgExt777[] = {8539,4197,628,445,628,1467,628,1467,628,1467,628,445,628,1467,628,1467,628,445,628,1467,628,445,628,445,628,445,628,1467,628,445,628,445,628,1467,628,445,628,445,628,1467,628,445,628,1467,628,445,628,445,628,445,628,1467,628,1467,628,445,628,1467,628,445,628,1467,628,1467,628,1467,639};
static const uint16_t kTvbgExt778[] = {9111,4396,616,517,616,517,616,1609,616,517,616,517,616,517,616,517,616,1609,616,517,616,517,616,1609,616,1609,616,1609,616,1609,616,517,616,517,616,1609,616,517,616,517,616,517,616,517,616,1609,616,517,616,517,616,517,616,1609,616,1609,616,1609,616,1609,616,517,616,1609,616,1609,634};
static const uint16_t kTvbgExt779[] = {806,2972,583,472,583,472,583,1139,583,472,583,1139,583,1139,583,472,583,472,583,1139,583,1139,583,1139,583,1139,583,1139,583,1139,583,1139,583,1139};
static const uint16_t kTvbgExt780[] = {806,2972,583,472,583,472,583,472,583,472,583,472,583,472,583,472,583,472,583,472,583,1139,583,1139,583,1139,583,1139,583,1139,583,1139,583,1139};
static const uint16_t kTvbgExt781[] = {512,2560,512,512,512,512,512,512,512,512,512,512,512,512,512,512,512,512,512,512,512,512};
static const uint16_t kTvbgExt782[] = {512,2560,512,512,512,512,512,512,512,512,512,512,512,512,512,512,512,512,512,512,512,512};
static const uint16_t kTvbgExt783[] = {8986,4541,483,625,483,625,483,625,483,625,483,625,483,625,483,625,483,1753,483,625,483,625,483,625,483,625,483,1753,483,1753,483,1753,483,625,483,625,483,625,483,625,483,625,483,625,483,625,483,1753,483,1753,483,1753,483,1753,483,1753,483,1753,483,1753,483,1753,483,625,483,625,484};
static const uint16_t kTvbgExt784[] = {2765,792,517,377,517,377,517,377,517,377,517,377,517,377,517,377,517,377,517,377,517,377,517,377,517,377,517,377,517,377,517,377,517,377,517,377,517,377,517,377,517,377,517,377};
static const uint16_t kTvbgExt785[] = {9066,4466,633,488,633,488,633,1607,633,488,633,488,633,488,633,1607,633,488,633,1607,633,1607,633,488,633,1607,633,1607,633,1607,633,488,633,1607,633,488,633,488,633,488,633,488,633,488,633,488,633,488,633,488,633,1607,633,1607,633,1607,633,1607,633,1607,633,1607,633,1607,633,1607,633};
static const uint16_t kTvbgExt786[] = {8940,4537,524,594,524,594,524,594,524,594,524,1722,524,594,524,1722,524,594,524,1722,524,1722,524,1722,524,1722,524,594,524,1722,524,594,524,1722,524,1722,524,1722,524,1722,524,594,524,1722,524,594,524,594,524,594,524,594,524,594,524,594,524,1722,524,594,524,1722,524,1722,524,1722,524};
static const uint16_t kTvbgExt787[] = {9088,4383,668,451,668,451,668,451,668,451,668,1575,668,451,668,1575,668,451,668,1575,668,1575,668,1575,668,1575,668,451,668,1575,668,451,668,1575,668,1575,668,1575,668,1575,668,451,668,1575,668,451,668,451,668,451,668,451,668,451,668,451,668,1575,668,451,668,1575,668,1575,668,1575,668};
static const uint16_t kTvbgExt788[] = {9066,4410,674,439,674,439,674,439,674,439,674,1581,674,439,674,1581,674,439,674,1581,674,1581,674,1581,674,1581,674,439,674,1581,674,439,674,1581,674,439,674,1581,674,1581,674,1581,674,1581,674,1581,674,439,674,439,674,1581,674,439,674,439,674,439,674,439,674,439,674,1581,674,1581,675};
static const uint16_t kTvbgExt789[] = {277,1831,277,1831,277,1831,277,777,277,777,277,777,277,1831,277,777,277,777,277,1831,277,777,277,777,277,777,277,777,277,777,277,777,277};
static const uint16_t kTvbgExt790[] = {9100,4402,660,475,660,475,660,475,660,475,660,475,660,1605,660,1605,660,475,660,1605,660,1605,660,1605,660,1605,660,1605,660,475,660,475,660,1605,660,1605,660,1605,660,1605,660,475,660,1605,660,475,660,475,660,475,660,475,660,475,660,475,660,1605,660,475,660,1605,660,1605,660,1605,660};
static const uint16_t kTvbgExt791[] = {8998,4484,588,547,588,547,588,547,588,547,588,547,588,1657,588,1657,588,547,588,1657,588,1657,588,1657,588,1657,588,1657,588,547,588,547,588,1657,588,1657,588,1657,588,1657,588,547,588,1657,588,547,588,547,588,547,588,547,588,547,588,547,588,1657,588,547,588,1657,588,1657,588,1657,595};
static const uint16_t kTvbgExt792[] = {9010,4358,615,432,615,432,615,432,615,432,615,432,615,432,615,1583,615,432,615,432,615,432,615,432,615,432,615,432,615,432,615,1583,615,432,615,432,615,1583,615,432,615,1583,615,432,615,432,615,432,615,432,615,1583,615,432,615,1583,615,432,615,1583,615,1583,615,1583,615,1583,605};
static const uint16_t kTvbgExt793[] = {9056,4416,642,480,642,480,642,480,642,480,642,480,642,480,642,1601,642,480,642,480,642,480,642,480,642,480,642,480,642,480,642,1601,642,480,642,480,642,1601,642,480,642,1601,642,480,642,480,642,480,642,480,642,1601,642,480,642,1601,642,480,642,1601,642,1601,642,1601,642,1601,642};
static const uint16_t kTvbgExt794[] = {3647,3540,926,855,926,855,926,855,926,855,926,855,926,855,926,855,926,855,926,855,926,855,926,2656,926,2656,926,2656,926,2656,926,2656,926,2656,926,2656,926,2656,926,2656,926,2656,926,2656,926,855,927};
static const uint16_t kTvbgExt795[] = {9090,4417,605,514,605,514,605,514,605,514,605,514,605,514,605,514,605,514,605,514,605,514,605,514,605,514,605,1647,605,514,605,514,605,514,605,514,605,514,605,514,605,514,605,514,605,514,605,514,605,514,605,1647,605,1647,605,1647,605,1647,605,1647,605,1647,605,1647,605,1647,606};
static const uint16_t kTvbgExt796[] = {9063,4403,660,458,660,1577,660,458,660,458,660,458,660,458,660,458,660,458,660,1577,660,1577,660,1577,660,458,660,1577,660,458,660,458,660,458,660,458,660,458,660,458,660,458,660,458,660,458,660,458,660,458,660,1577,660,1577,660,1577,660,1577,660,1577,660,1577,660,1577,660,1577,660};
static const uint16_t kTvbgExt797[] = {9089,4385,682,437,682,437,682,437,682,437,682,437,682,437,682,437,682,437,682,437,682,437,682,437,682,437,682,1556,682,437,682,437,682,437,682,437,682,437,682,437,682,437,682,437,682,437,682,437,682,437,682,1556,682,1556,682,1556,682,1556,682,1556,682,1556,682,1556,682,1556,681};
static const uint16_t kTvbgExt798[] = {9074,4425,642,482,642,482,642,482,642,482,642,482,642,482,642,482,642,482,642,1603,642,1603,642,1603,642,1603,642,1603,642,1603,642,1603,642,1603,642,482,642,1603,642,482,642,482,642,1603,642,482,642,482,642,482,642,1603,642,482,642,1603,642,1603,642,482,642,1603,642,1603,642,1603,636};
static const uint16_t kTvbgExt799[] = {493,11351,493,7403,493,7403,493,7403,493,11351,493,11351,493,11351,493,11351,493,11351,493,7403,493,7403,494};
static const uint16_t kTvbgExt800[] = {114,11635,114,11635,114,11635,114,7788,114,7788,112};
static const uint16_t kTvbgExt801[] = {750,6000,624,2600,624,2600,624,2600,624,2600,624,1500,624,2600,624,2600,624,2600,624,2600,624,2600,624,2600,624,1500,624,1500,624};
static const uint16_t kTvbgExt802[] = {511,1589,511,1589,511,539,511,539,511,539,511,539,511,1589,511,539,511,1589,511,1589,511,539,511,1589,511,539,511,539,511,539,511,539,512};
static const uint16_t kTvbgExt803[] = {350,6000,324,2800,324,2800,324,2800,324,2800,324,1700,324,2800,324,2800,324,2800,324,2800,324,2800,324,2800,324,2800,324,2800,324,2800,324,2800,324,2800,324};
static const uint16_t kTvbgExt804[] = {8458,4182,555,1549,555,1549,555,496,555,496,555,496,555,496,555,1549,555,496,555,1549,555,1549,555,496,555,1549,555,496,555,496,555,496,555,496,555};
static const uint16_t kTvbgExt805[] = {8650,4000,713,1394,713,1394,713,342,713,342,713,342,713,342,713,342,713,342,713,1394,713,1394,713,1394,713,342,713,1394,713,342,713,342,713,342,709};
static const uint16_t kTvbgExt806[] = {9201,4309,739,384,739,1508,739,384,739,384,739,384,739,384,739,384,739,1508,739,1508,739,384,739,384,739,384,739,384,739,1508,739,1508,739,384,739,384,739,1508,739,1508,739,384,739,384,739,384,739,384,739,384,739,1508,739,384,739,384,739,1508,739,1508,739,1508,739,1508,739,1508,737};
static const uint16_t kTvbgExt807[] = {8403,4233,475,1630,475,1630,475,577,475,577,475,577,475,577,475,1630,475,577,475,1630,475,1630,475,577,475,1630,475,577,475,577,475,577,475,577,475};
static const uint16_t kTvbgExt808[] = {8481,4153,602,1500,602,1500,602,455,602,455,602,455,602,455,602,455,602,455,602,1500,602,1500,602,1500,602,455,602,1500,602,455,602,455,602,455,603};
static const uint16_t kTvbgExt809[] = {8465,4165,528,1573,528,1573,528,529,528,529,528,529,528,1573,528,529,528,1573,528,1573,528,1573,528,1573,528,529,528,1573,528,529,528,529,528,529,532};
static const uint16_t kTvbgExt810[] = {9047,4437,600,505,600,505,600,505,600,505,600,505,600,1623,600,505,600,505,600,505,600,505,600,505,600,1623,600,505,600,505,600,505,600,505,600,505,600,505,600,505,600,505,600,505,600,505,600,505,600,505,600,1623,600,1623,600,1623,600,1623,600,1623,600,1623,600,1623,600,1623,603};
static const uint16_t kTvbgExt811[] = {9082,4355,658,455,658,455,658,455,658,455,658,455,658,1559,658,455,658,455,658,455,658,455,658,455,658,1559,658,455,658,455,658,455,658,455,658,455,658,455,658,455,658,455,658,455,658,455,658,455,658,455,658,1559,658,1559,658,1559,658,1559,658,1559,658,1559,658,1559,658,1559,658};
static const uint16_t kTvbgExt812[] = {4609,4454,630,1635,630,1635,630,504,630,1635,630,504,630,504,630,504,630,504,630,1635,630,1635,630,504,630,1635,630,504,630,504,630,504,630,504,630,504,630,1635,630,504,630,1635,630,504,630,504,630,504,630,504,630,1635,630,504,630,1635,630,504,630,1635,630,1635,630,1635,630,1635,623};
static const uint16_t kTvbgExt813[] = {8928,4303,615,435,615,1539,615,1539,615,435,615,435,615,435,615,435,615,1539,615,435,615,435,615,1539,615,1539,615,1539,615,1539,615,1539,615,435,615,435,615,1539,615,1539,615,435,615,435,615,435,615,435,615,435,615,1539,615,435,615,435,615,1539,615,1539,615,1539,615,1539,615,1539,603};
static const uint16_t kTvbgExt814[] = {9165,4328,697,1552,697,428,697,428,697,428,697,428,697,428,697,1552,697,428,697,428,697,1552,697,1552,697,1552,697,1552,697,1552,697,428,697,1552,697,428,697,1552,697,428,697,1552,697,428,697,428,697,428,697,428,697,1552,697,428,697,1552,697,428,697,1552,697,1552,697,1552,697,1552,708};
static const uint16_t kTvbgExt815[] = {9065,4415,623,480,623,1584,623,1584,623,480,623,480,623,480,623,480,623,1584,623,1584,623,1584,623,480,623,1584,623,480,623,1584,623,1584,623,480,623,1584,623,480,623,1584,623,1584,623,1584,623,480,623,480,623,480,623,480,623,1584,623,480,623,480,623,480,623,1584,623,1584,623,1584,622};
static const uint16_t kTvbgExt816[] = {9000,4500,629,1617,629,1617,629,495,629,495,629,495,629,495,629,495,629,495,629,495,629,495,629,1617,629,1617,629,1617,629,1617,629,1617,629,1617,629,495,629,495,629,495,629,495,629,495,629,495,629,495,629,495,629,1617,629,1617,629,1617,629,1617,629,1617,629,1617,629,1617,629,1617,632};
static const uint16_t kTvbgExt817[] = {8800,4400,550,550,550,1650,550,550,550,550,550,550,550,550,550,550,550,1650,550,1650,550,1650,550,550,550,1650,550,550,550,550,550,550,550,550,550,550,550,550,550,550,550,1650,550,1650,550,550,550,550,550,550,550,1650,550,1650,550,1650,550,550,550,550,550,1650,550,1650,550,1650,550};
static const uint16_t kTvbgExt818[] = {9031,4432,571,493,571,493,571,1640,571,493,571,493,571,493,571,493,571,493,571,1640,571,1640,571,493,571,1640,571,1640,571,1640,571,1640,571,1640,571,493,571,493,571,493,571,1640,571,493,571,493,571,493,571,493,571,1640,571,1640,571,1640,571,493,571,1640,571,1640,571,1640,571,1640,573};
static const uint16_t kTvbgExt819[] = {8959,4467,557,552,557,1678,557,1678,557,1678,557,552,557,1678,557,1678,557,552,557,1678,557,552,557,552,557,552,557,1678,557,552,557,552,557,1678,557,1678,557,552,557,1678,557,1678,557,1678,557,1678,557,1678,557,552,557,552,557,1678,557,552,557,552,557,552,557,552,557,552,557,1678,557};
static const uint16_t kTvbgExt820[] = {795,889,795,889,795,889,795,889,795,889,795,889,795,889,795,889,795,889,795,889,795,889,795,889,795,889};
static const uint16_t kTvbgExt821[] = {4655,4339,702,1535,702,417,702,1535,702,1535,702,417,702,1535,702,417,702,417,702,1535,702,417,702,1535,702,1535,702,417,702,1535,702,417,702,417,702,417,702,417,702,417,702,417,702,1535,702,1535,702,417,702,417,702,1535,702,1535,702,1535,702,1535,702,417,702,417,702,1535,702,1535,721};
static const uint16_t kTvbgExt822[] = {4578,4398,627,1609,627,492,627,1609,627,1609,627,492,627,1609,627,492,627,492,627,1609,627,492,627,1609,627,1609,627,492,627,1609,627,492,627,492,627,492,627,492,627,492,627,492,627,1609,627,1609,627,492,627,492,627,1609,627,1609,627,1609,627,1609,627,492,627,492,627,1609,627,1609,627};
static const uint16_t kTvbgExt823[] = {9101,4374,641,486,641,486,641,1595,641,486,641,486,641,486,641,486,641,486,641,1595,641,1595,641,486,641,1595,641,1595,641,1595,641,1595,641,1595,641,486,641,486,641,486,641,1595,641,486,641,486,641,486,641,486,641,1595,641,1595,641,1595,641,486,641,1595,641,1595,641,1595,641,1595,641};
static const uint16_t kTvbgExt824[] = {9047,4377,668,464,668,1574,668,1574,668,1574,668,464,668,1574,668,1574,668,464,668,1574,668,464,668,464,668,464,668,1574,668,464,668,464,668,1574,668,464,668,464,668,1574,668,464,668,1574,668,464,668,464,668,464,668,1574,668,1574,668,464,668,1574,668,464,668,1574,668,1574,668,1574,668};
static const uint16_t kTvbgExt825[] = {4549,4445,605,1642,605,506,605,1642,605,1642,605,506,605,1642,605,506,605,506,605,1642,605,506,605,1642,605,1642,605,506,605,1642,605,506,605,506,605,506,605,506,605,506,605,506,605,1642,605,1642,605,506,605,506,605,1642,605,1642,605,1642,605,1642,605,506,605,506,605,1642,605,1642,604};
static const uint16_t kTvbgExt826[] = {9062,4467,589,1662,589,1662,589,1662,589,522,589,1662,589,1662,589,1662,589,1662,589,522,589,522,589,522,589,1662,589,522,589,522,589,522,589,522,589,522,589,522,589,522,589,1662,589,522,589,522,589,522,589,522,589,1662,589,1662,589,1662,589,522,589,1662,589,1662,589,1662,589,1662,587};
static const uint16_t kTvbgExt827[] = {2487,515,1278,515,661,515,1278,515,661,515,1278,515,661,515,661,515,1278,515,661,515,661,515,661,515,661};
static const uint16_t kTvbgExt828[] = {1024,3072,1024,3072,1024,3072,1024,3072,1024,3072,1024,3072,1024,3072,1024,3072,1024,3072,1024,3072,1024,3072,1024,3072,1024,3072,1024,3072,1024,3072,1024,3072,1024,2048,1024,3072,1024,2048,1024,3072,1024,2048,1024,3072,1024,2048,1024,3072,1024,3072,1024,2048,1024,2048,1024,3072,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024};
static const uint16_t kTvbgExt829[] = {1024,3072,1024,3072,1024,3072,1024,3072,1024,3072,1024,3072,1024,3072,1024,3072,1024,3072,1024,3072,1024,3072,1024,3072,1024,3072,1024,3072,1024,3072,1024,3072,1024,2048,1024,3072,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,3072,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,3072,1024,2048,1024,2048,1024,3072,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,3072,1024,2048,1024,3072,1024,3072,1024,3072,1024,3072,1024,2048,1024,2048,1024,3072,1024,2048,1024,3072,1024,3072,1024,2048,1024,3072,1024,2048,1024,3072,1024};
static const uint16_t kTvbgExt830[] = {1024,3072,1024,3072,1024,3072,1024,3072,1024,3072,1024,3072,1024,3072,1024,3072,1024,3072,1024,3072,1024,3072,1024,3072,1024,3072,1024,3072,1024,3072,1024,3072,1024,2048,1024,3072,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,3072,1024,3072,1024,2048,1024,2048,1024,3072,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024};
static const uint16_t kTvbgExt831[] = {3518,1697,460,396,460,1258,460,396,460,396,460,396,460,396,460,396,460,396,460,396,460,396,460,396,460,396,460,396,460,1258,460,396,460,396,460,396,460,396,460,396,460,396,460,1258,460,396,460,396,460,1258,460,396,460,396,460,396,460,396,460,396,460,396,460,396,460,396,460,1258,460,396,460,1258,460,1258,460,1258,460,1258,460,396,460,396,460,1258,460,396,460,1258,460,1258,460,396,460,1258,460,396,460,1258,460};
static const uint16_t kTvbgExt832[] = {2723,847,468,411,468,411,468,411,468,411,468,411,468,411,468,411,468,411,468,411,468,411,468,411,468,411,468,411,468,411,468,411,468,411,468,411,468,411,468,411,468,411,468,411};
static const uint16_t kTvbgExt833[] = {8969,4508,550,643,550,1631,550,1631,550,1631,550,643,550,1631,550,1631,550,643,550,1631,550,643,550,643,550,643,550,1631,550,643,550,643,550,1631,550,643,550,643,550,1631,550,643,550,1631,550,643,550,643,550,643,550,1631,550,1631,550,643,550,1631,550,643,550,1631,550,1631,550,1631,538};
static const uint16_t kTvbgExt834[] = {320,1806,320,1806,320,1806,320,741,320,741,320,741,320,1806,320,741,320,1806,320,1806,320,1806,320,741,320,741,320,1806,320,741,320,741,315};
static const uint16_t kTvbgExt835[] = {9100,4402,660,1605,660,1605,660,475,660,475,660,475,660,475,660,475,660,1605,660,475,660,1605,660,475,660,1605,660,1605,660,1605,660,1605,660,475,660,475,660,475,660,475,660,1605,660,475,660,475,660,475,660,475,660,1605,660,1605,660,1605,660,475,660,1605,660,1605,660,1605,660,1605,660};
static const uint16_t kTvbgExt836[] = {2477,487,1296,487,674,487,1296,487,674,487,1296,487,674,487,674,487,1296,487,674,487,674,487,674,487,674};
static const uint16_t kTvbgExt837[] = {9100,4351,690,422,690,422,690,422,690,1549,690,422,690,422,690,422,690,422,690,1549,690,1549,690,1549,690,422,690,1549,690,1549,690,1549,690,1549,690,422,690,1549,690,422,690,1549,690,422,690,422,690,422,690,422,690,1549,690,422,690,1549,690,422,690,1549,690,1549,690,1549,690,1549,691};
static const uint16_t kTvbgExt838[] = {9008,4430,626,1617,626,1617,626,1617,626,492,626,1617,626,492,626,492,626,492,626,1617,626,492,626,492,626,1617,626,492,626,1617,626,1617,626,492,626,492,626,1617,626,1617,626,1617,626,492,626,492,626,492,626,492,626,1617,626,492,626,492,626,492,626,1617,626,1617,626,1617,626,1617,625};
static const uint16_t kTvbgExt839[] = {9193,4334,734,390,734,390,734,390,734,390,734,390,734,390,734,390,734,1517,734,1517,734,1517,734,390,734,1517,734,1517,734,1517,734,1517,734,390,734,1517,734,1517,734,390,734,390,734,1517,734,390,734,390,734,390,734,390,734,390,734,1517,734,1517,734,390,734,1517,734,1517,734,1517,733};
static const uint16_t kTvbgExt840[] = {4525,4445,617,1639,617,1639,617,1639,617,496,617,496,617,496,617,496,617,496,617,1639,617,1639,617,1639,617,496,617,496,617,496,617,496,617,496,617,496,617,1639,617,496,617,496,617,496,617,496,617,496,617,496,617,1639,617,496,617,1639,617,1639,617,1639,617,1639,617,1639,617,1639,615};
static const uint16_t kTvbgExt841[] = {9000,4500,563,562,563,1687,563,1687,563,562,563,562,563,562,563,562,563,1687,563,1687,563,562,563,562,563,1687,563,1687,563,1687,563,1687,563,562,563,1687,563,1687,563,562,563,562,563,562,563,562,563,562,563,562,563,562,563,562,563,1687,563,1687,563,1687,563,1687,563,1687,563,1687,563};
static const uint16_t kTvbgExt842[] = {4014,3970,526,967,526,1970,526,967,526,1970,526,967,526,967,526,1970,526,1970,526,1970,526,967,526,1970,526,1970,526,1970,526,967,526,1970,526,967,526,1970,526,1970,526,967,526,967,526,967,526,1970,526,967,526,967,523};
static const uint16_t kTvbgExt843[] = {8978,4522,575,550,575,1674,575,1674,575,550,575,550,575,550,575,550,575,1674,575,1674,575,1674,575,550,575,1674,575,550,575,1674,575,1674,575,550,575,550,575,1674,575,1674,575,1674,575,1674,575,550,575,550,575,550,575,1674,575,550,575,550,575,550,575,550,575,1674,575,1674,575,1674,549};
static const uint16_t kTvbgExt844[] = {291,2157,291,2157,291,2157,291,924,291,924,291,924,291,2157,291,924,291,924,291,2157,291,924,291,924,291,924,291,924,291,924,291,924,300};
static const uint16_t kTvbgExt845[] = {564,1878,564,1878,564,1878,564,662,564,662,564,662,564,1878,564,662,564,662,564,1878,564,662,564,662,564,662,564,662,564,662,564,662,549};
static const uint16_t kTvbgExt846[] = {300,1950,300,1950,300,1950,300,880,300,880,300,880,300,1950,300,880,300,880,300,1950,300,880,300,880,300,880,300,880,300,880,300,880,300};
static const uint16_t kTvbgExt847[] = {9107,4419,660,466,660,1587,660,1587,660,466,660,466,660,466,660,466,660,1587,660,1587,660,1587,660,1587,660,1587,660,466,660,1587,660,466,660,466,660,466,660,1587,660,466,660,1587,660,1587,660,466,660,466,660,466,660,1587,660,466,660,1587,660,466,660,466,660,1587,660,1587,660,1587,652};
static const uint16_t kTvbgExt848[] = {2600,1900,320,320,320,320,320,320,320,320,320,320,320,320,320,320,320,320,320,320,320,320,320,320,320,320,320,320,320,320,320,320,320,320,320,320,320,320,320,320,320,320,320,320,320,320,320,320,320,320,320,320,320,320,320,320,320,320,320,320,320,320,320,320,320,320};
static const uint16_t kTvbgExt849[] = {8677,4166,628,1507,628,441,628,1507,628,441,628,441,628,441,628,441,628,1507,628,1507,628,1507,628,441,628,1507,628,1507,628,1507,628,1507,628,441,628,441,628,441,628,1507,628,441,628,441,628,441,628,441,628,1507,628,1507,628,1507,628,441,628,1507,628,1507,628,1507,628,1507,628,441,624};
static const uint16_t kTvbgExt850[] = {300,13396,300,1021,300,1021,300,1021,300,1021,300,2152,300,1021,300,1021,300,1021,300,2152,300,1021,300,2152,300,2152,300,1021,300,2152,300,2152,300,2152,300,2152,300,2152,300,2152,300,2152,300,2152,300,1021,300,1021,300,1021,300,1021,300,1021,300,1021,300,1021,300,1021,300,2152,300,2152,300,2152,300};
static const uint16_t kTvbgExt851[] = {9050,4498,538,590,538,590,538,590,538,590,538,590,538,590,538,1712,538,590,538,590,538,590,538,590,538,590,538,590,538,590,538,1712,538,590,538,590,538,1712,538,590,538,1712,538,590,538,590,538,590,538,590,538,1712,538,590,538,1712,538,590,538,1712,538,1712,538,1712,538,1712,538};
static const uint16_t kTvbgExt852[] = {8800,4400,550,550,550,550,550,550,550,1650,550,1650,550,550,550,550,550,550,550,1650,550,1650,550,1650,550,550,550,550,550,1650,550,1650,550,1650,550,550,550,1650,550,1650,550,550,550,550,550,550,550,1650,550,1650,550,1650,550,550,550,550,550,1650,550,1650,550,1650,550,550,550,550,550};
static const uint16_t kTvbgExt853[] = {8800,4400,550,550,550,550,550,550,550,1650,550,1650,550,550,550,550,550,550,550,550,550,550,550,550,550,1650,550,1650,550,550,550,550,550,550,550,1650,550,550,550,550,550,1650,550,1650,550,1650,550,550,550,550,550,550,550,1650,550,1650,550,550,550,550,550,550,550,1650,550,1650,550};
static const uint16_t kTvbgExt854[] = {9040,4420,622,491,622,491,622,491,622,1605,622,1605,622,491,622,491,622,491,622,1605,622,491,622,491,622,1605,622,491,622,1605,622,1605,622,1605,622,491,622,491,622,1605,622,491,622,1605,622,491,622,491,622,491,622,1605,622,1605,622,491,622,1605,622,491,622,1605,622,1605,622,1605,622};
static const uint16_t kTvbgExt855[] = {9082,4420,642,475,642,475,642,475,642,1596,642,1596,642,475,642,475,642,475,642,1596,642,475,642,475,642,1596,642,475,642,1596,642,1596,642,1596,642,475,642,475,642,475,642,1596,642,475,642,475,642,475,642,475,642,1596,642,1596,642,1596,642,475,642,1596,642,1596,642,1596,642,1596,642};
static const uint16_t kTvbgExt856[] = {9048,4481,578,547,578,547,578,547,578,547,578,547,578,547,578,547,578,1671,578,547,578,1671,578,1671,578,1671,578,547,578,1671,578,1671,578,547,578,1671,578,1671,578,547,578,547,578,547,578,547,578,547,578,547,578,547,578,547,578,1671,578,1671,578,1671,578,1671,578,1671,578,1671,585};
static const uint16_t kTvbgExt857[] = {3576,1707,500,376,500,1270,500,376,500,376,500,376,500,376,500,376,500,376,500,376,500,376,500,376,500,376,500,376,500,1270,500,376,500,376,500,376,500,376,500,376,500,376,500,376,500,376,500,376,500,1270,500,376,500,376,500,376,500,376,500,376,500,376,500,376,500,376,500,1270,500,376,500,1270,500,1270,500,1270,500,1270,500,376,500,376,500,1270,500,376,500,1270,500,1270,500,1270,500,1270,500,376,500,1270,500};
static const uint16_t kTvbgExt858[] = {9104,4366,657,1589,657,461,657,461,657,461,657,461,657,461,657,461,657,461,657,461,657,1589,657,1589,657,1589,657,1589,657,1589,657,1589,657,1589,657,461,657,461,657,461,657,461,657,461,657,461,657,461,657,461,657,1589,657,1589,657,1589,657,1589,657,1589,657,1589,657,1589,657,1589,647};
static const uint16_t kTvbgExt859[] = {429,1994,429,1994,429,1994,429,781,429,781,429,781,429,1994,429,781,429,781,429,1994,429,781,429,781,429,781,429,781,429,781,429,781,415};
static const uint16_t kTvbgExt860[] = {571,5008,571,5008,571,426,571,5008,571,426,571,5008,571,5008,571,426,571,5008,571,5008,571,426,571,5008,571,5008,571,5008,571,426,571,5008,571,5008,571,426,571,5008,571,5008,571,426,568};
static const uint16_t kTvbgExt861[] = {576,420,576,4004,576,4004,576,420,576,4004,576,420,576,4004,576,4004,576,420,576,4004,576,4004,576,420,576,4004,576,4004,576,4004,576,420,576};
static const uint16_t kTvbgExt862[] = {9078,4671,663,1607,663,497,663,497,663,497,663,1607,663,1607,663,1607,663,497,663,497,663,1607,663,1607,663,1607,663,497,663,497,663,497,663,1607,663,497,663,1607,663,497,663,1607,663,497,663,497,663,1607,663,497,663,1607,663,497,663,1607,663,497,663,1607,663,1607,663,497,663,1607,662};
static const uint16_t kTvbgExt863[] = {9038,4447,577,543,577,543,577,1667,577,543,577,543,577,543,577,1667,577,543,577,1667,577,1667,577,543,577,1667,577,1667,577,1667,577,543,577,1667,577,1667,577,1667,577,1667,577,543,577,1667,577,543,577,543,577,1667,577,543,577,543,577,543,577,1667,577,543,577,1667,577,1667,577,543,577};
static const uint16_t kTvbgExt864[] = {2483,507,1287,508,687,508,1287,508,687,508,1287,508,687,508,687,508,687,508,1287,508,687,508,1287,508,1287,508,1287,508,687,508,687,508,1287,508,687,508,687,508,1287,508,687,508};
static const uint16_t kTvbgExt865[] = {3945,3983,454,995,454,1994,454,1994,454,1994,454,995,454,995,454,1994,454,995,454,1994,454,995,454,1994,454,995,454,1994,454,995,454,995,454,995,454,1994,454,1994,454,995,454,1994,454,995,454,1994,454,995,454,1994,453};
static const uint16_t kTvbgExt866[] = {8625,4500,604,500,604,1604,604,500,604,500,604,1604,604,500,604,1604,604,1604,604,500,604,500,604,1604,604,1604,604,500,604,1604,604,1604,604,500,604,1604,604,1604,604,500,604,1604,604,500,604,500,604,1604,604,1604,604,500,604,500,604,1604,604,500,604,1604,604,1604,604,500,604,500,604};
static const uint16_t kTvbgExt867[] = {8625,4500,604,500,604,1604,604,500,604,500,604,1604,604,500,604,1604,604,1604,604,500,604,500,604,1604,604,1604,604,500,604,1604,604,1604,604,500,604,1604,604,1604,604,1604,604,500,604,500,604,500,604,1604,604,500,604,500,604,500,604,500,604,1604,604,1604,604,1604,604,500,604,1604,604};
static const uint16_t kTvbgExt868[] = {2667,889,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444};
static const uint16_t kTvbgExt869[] = {762,3077,666,4414,666,4414,666,6948,666,4414,666,4414,666,4414,666,6948,666,4414,666,4414,666,4414,666,4414,673};
static const uint16_t kTvbgExt870[] = {8004,4044,550,500,532,1550,550,500,550,500,550,500,532,1550,550,500,550,500,550,500,550,500,550,500,550,500,550,500,550,500,550,500,550,500,533};
static const uint16_t kTvbgExt871[] = {9068,4435,620,503,620,503,620,503,620,503,620,503,620,503,620,1627,620,1627,620,1627,620,1627,620,1627,620,1627,620,1627,620,1627,620,503,620,503,620,1627,620,1627,620,1627,620,1627,620,1627,620,503,620,503,620,1627,620,503,620,503,620,503,620,503,620,503,620,1627,620,1627,620,503,621};
static const uint16_t kTvbgExt872[] = {4000,1600,400,400,400,1200,400,400,400,400,400,400,400,400,400,400,400,400,400,400,400,400,400,400,400,400,400,400,400,1200,400,400,400,400,400,400,400,400,400,400,400,400,400,400,400,400,400,400,400,1200,400,400,400,1200,400,400,400,400,400,400,400,400,400,400,400,400,400,1200,400,400,400,1200,400,1200,400,1200,400,1200,400,400,400,1200,400,1200,400,1200,400,1200,400,1200,400,1200,400,1200,400,400,400,400,400};
static const uint16_t kTvbgExt873[] = {3653,3044,1029,646,1029,646,1029,646,1029,646,1029,646,1029,646,1029,646,1029,646,1029,646,1029,646,1029,2235,1029,2235,1029,2235,1029,2235,1029,2235,1029,2235,1029,2235,1029,2235,1029,2235,1029,2235,1029,2235,1029,646,1029};
static const uint16_t kTvbgExt874[] = {3595,1642,539,332,539,1206,539,332,539,332,539,332,539,332,539,332,539,332,539,332,539,332,539,332,539,332,539,332,539,1206,539,332,539,332,539,332,539,332,539,332,539,332,539,332,539,332,539,332,539,1206,539,332,539,332,539,332,539,332,539,332,539,332,539,332,539,332,539,1206,539,332,539,1206,539,1206,539,1206,539,1206,539,332,539,332,539,1206,539,332,539,1206,539,1206,539,1206,539,1206,539,332,539,1206,537};
static const uint16_t kTvbgExt875[] = {3595,1642,539,332,539,1206,539,332,539,332,539,332,539,332,539,332,539,332,539,332,539,332,539,332,539,332,539,332,539,1206,539,332,539,332,539,332,539,332,539,332,539,332,539,1206,539,332,539,332,539,1206,539,332,539,332,539,332,539,332,539,332,539,332,539,332,539,332,539,1206,539,332,539,1206,539,1206,539,1206,539,1206,539,332,539,332,539,1206,539,332,539,1206,539,1206,539,332,539,1206,539,332,539,1206,537};
static const uint16_t kTvbgExt876[] = {3595,1642,539,332,539,1206,539,332,539,332,539,332,539,332,539,332,539,332,539,332,539,332,539,332,539,332,539,332,539,1206,539,332,539,332,539,332,539,332,539,332,539,332,539,1206,539,1206,539,332,539,1206,539,332,539,332,539,332,539,332,539,332,539,332,539,332,539,332,539,1206,539,332,539,1206,539,1206,539,1206,539,1206,539,332,539,332,539,1206,539,332,539,1206,539,1206,539,332,539,332,539,332,539,1206,537};
static const uint16_t kTvbgExt877[] = {3565,1659,535,343,535,1212,535,343,535,343,535,343,535,343,535,343,535,343,535,343,535,343,535,343,535,343,535,343,535,1212,535,343,535,343,535,343,535,343,535,343,535,343,535,343,535,343,535,343,535,1212,535,343,535,1212,535,343,535,343,535,343,535,343,535,343,535,343,535,1212,535,343,535,1212,535,1212,535,1212,535,1212,535,343,535,1212,535,1212,535,1212,535,1212,535,1212,535,1212,535,1212,535,343,535,343,536};
static const uint16_t kTvbgExt878[] = {3601,1622,576,302,576,1171,576,302,576,302,576,302,576,302,576,302,576,302,576,302,576,302,576,302,576,302,576,302,576,1171,576,302,576,302,576,302,576,302,576,302,576,302,576,302,576,302,576,302,576,1171,576,302,576,302,576,302,576,302,576,302,576,302,576,302,576,302,576,1171,576,302,576,1171,576,1171,576,1171,576,1171,576,302,576,302,576,1171,576,302,576,1171,576,1171,576,1171,576,1171,576,302,576,1171,576};
static const uint16_t kTvbgExt879[] = {3556,1666,491,355,491,1225,491,355,491,355,491,355,491,355,491,355,491,355,491,355,491,355,491,355,491,355,491,355,491,1225,491,355,491,355,491,355,491,355,491,355,491,355,491,1225,491,355,491,355,491,1225,491,355,491,355,491,355,491,355,491,355,491,355,491,355,491,355,491,1225,491,355,491,1225,491,1225,491,1225,491,1225,491,355,491,355,491,1225,491,355,491,1225,491,1225,491,355,491,1225,491,355,491,1225,491};
static const uint16_t kTvbgExt880[] = {3494,1769,369,504,369,1372,369,504,369,504,369,504,369,504,369,504,369,504,369,504,369,504,369,504,369,504,369,504,369,1372,369,504,369,504,369,504,369,504,369,504,369,504,369,1372,369,504,369,504,369,1372,369,504,369,504,369,504,369,504,369,504,369,504,369,504,369,504,369,1372,369,504,369,1372,369,1372,369,1372,369,1372,369,504,369,504,369,1372,369,504,369,1372,369,1372,369,504,369,1372,369,504,369,1372,382};
static const uint16_t kTvbgExt881[] = {3521,1723,452,417,452,1288,452,417,452,417,452,417,452,417,452,417,452,417,452,417,452,417,452,417,452,417,452,417,452,1288,452,417,452,417,452,417,452,417,452,417,452,417,452,417,452,417,452,417,452,1288,452,417,452,417,452,417,452,417,452,417,452,417,452,417,452,417,452,417,452,1288,452,417,452,1288,452,417,452,417,452,1288,452,417,452,417,452,1288,452,417,452,1288,452,417,452,417,452,1288,452,1288,454};
static const uint16_t kTvbgExt882[] = {3521,1723,452,417,452,1288,452,417,452,417,452,417,452,417,452,417,452,417,452,417,452,417,452,417,452,417,452,417,452,1288,452,417,452,417,452,417,452,417,452,417,452,417,452,1288,452,417,452,417,452,1288,452,1288,452,417,452,417,452,417,452,417,452,417,452,417,452,417,452,1288,452,417,452,1288,452,417,452,1288,452,417,452,417,452,1288,452,417,452,417,452,1288,452,417,452,417,452,417,452,417,452,417,454};
static const uint16_t kTvbgExt883[] = {3521,1723,452,417,452,1288,452,417,452,417,452,417,452,417,452,417,452,417,452,417,452,417,452,417,452,417,452,417,452,1288,452,417,452,417,452,417,452,417,452,417,452,417,452,1288,452,417,452,417,452,1288,452,417,452,417,452,417,452,417,452,417,452,1288,452,417,452,417,452,1288,452,417,452,1288,452,1288,452,1288,452,1288,452,417,452,417,452,1288,452,417,452,1288,452,1288,452,417,452,417,452,417,452,1288,454};
static const uint16_t kTvbgExt884[] = {3521,1723,452,417,452,1288,452,417,452,417,452,417,452,417,452,417,452,417,452,417,452,417,452,417,452,417,452,417,452,1288,452,417,452,417,452,417,452,417,452,417,452,417,452,1288,452,417,452,417,452,1288,452,1288,452,417,452,417,452,417,452,417,452,1288,452,417,452,417,452,1288,452,417,452,1288,452,417,452,1288,452,417,452,417,452,1288,452,417,452,417,452,1288,452,417,452,417,452,1288,452,417,452,417,454};
static const uint16_t kTvbgExt885[] = {3570,1663,541,336,541,1208,541,336,541,336,541,336,541,336,541,336,541,336,541,336,541,336,541,336,541,336,541,336,541,1208,541,336,541,336,541,336,541,336,541,336,541,336,541,336,541,1208,541,336,541,1208,541,336,541,336,541,1208,541,1208,541,1208,541,336,541,336,541,336,541,1208,541,336,541,1208,541,1208,541,1208,541,1208,541,336,541,336,541,1208,541,336,541,336,541,336,541,336,541,336,541,336,541,1208,542};
static const uint16_t kTvbgExt886[] = {3573,1682,475,394,475,1269,475,394,475,394,475,394,475,394,475,394,475,394,475,394,475,394,475,394,475,394,475,394,475,1269,475,394,475,394,475,394,475,394,475,394,475,394,475,394,475,394,475,394,475,1269,475,394,475,394,475,394,475,394,475,394,475,394,475,394,475,394,475,1269,475,394,475,1269,475,1269,475,1269,475,1269,475,394,475,394,475,1269,475,394,475,1269,475,1269,475,1269,475,1269,475,394,475,1269,469};
static const uint16_t kTvbgExt887[] = {3573,1682,475,394,475,1269,475,394,475,394,475,394,475,394,475,394,475,394,475,394,475,394,475,394,475,394,475,394,475,1269,475,394,475,394,475,394,475,394,475,394,475,394,475,1269,475,1269,475,394,475,1269,475,394,475,394,475,394,475,394,475,394,475,394,475,394,475,394,475,1269,475,394,475,1269,475,1269,475,1269,475,1269,475,394,475,394,475,1269,475,394,475,1269,475,1269,475,394,475,394,475,394,475,1269,469};
static const uint16_t kTvbgExt888[] = {3559,1681,478,392,478,1267,478,392,478,392,478,392,478,392,478,392,478,392,478,392,478,392,478,392,478,392,478,392,478,1267,478,392,478,392,478,392,478,392,478,392,478,392,478,392,478,1267,478,392,478,1267,478,392,478,392,478,392,478,392,478,392,478,392,478,392,478,392,478,1267,478,392,478,1267,478,1267,478,1267,478,1267,478,392,478,392,478,1267,478,392,478,1267,478,1267,478,1267,478,392,478,392,478,1267,475};
static const uint16_t kTvbgExt889[] = {3527,1711,488,387,488,1256,488,387,488,387,488,387,488,387,488,387,488,387,488,387,488,387,488,387,488,387,488,387,488,1256,488,387,488,387,488,387,488,387,488,387,488,387,488,387,488,1256,488,387,488,1256,488,387,488,1256,488,387,488,1256,488,387,488,387,488,387,488,387,488,1256,488,387,488,1256,488,1256,488,1256,488,1256,488,387,488,387,488,1256,488,1256,488,1256,488,387,488,1256,488,387,488,387,488,1256,486};
static const uint16_t kTvbgExt890[] = {3570,1654,510,358,510,1235,510,358,510,358,510,358,510,358,510,358,510,358,510,358,510,358,510,358,510,358,510,358,510,1235,510,358,510,358,510,358,510,358,510,358,510,358,510,358,510,358,510,358,510,1235,510,358,510,358,510,358,510,1235,510,358,510,358,510,1235,510,358,510,358,510,358,510,358,510,358,510,358,510,358,510,358,510,358,510,1235,510,358,510,1235,510,1235,510,1235,510,1235,510,358,510,358,510,1235,510,358,510,1235,510,358,510,1235,510,1235,510,1235,510,1235,505};
static const uint16_t kTvbgExt891[] = {3572,1688,465,384,465,1252,465,384,465,384,465,384,465,384,465,384,465,384,465,384,465,384,465,384,465,384,465,384,465,1252,465,384,465,384,465,384,465,384,465,384,465,384,465,384,465,384,465,384,465,1252,465,384,465,384,465,384,465,1252,465,384,465,384,465,1252,465,384,465,384,465,384,465,384,465,384,465,384,465,384,465,384,465,384,465,1252,465,384,465,1252,465,1252,465,1252,465,1252,465,384,465,384,465,1252,465,384,465,1252,465,384,465,1252,465,1252,465,1252,465,1252,465};
static const uint16_t kTvbgExt892[] = {3487,1694,449,387,449,1264,449,387,449,387,449,387,449,387,449,387,449,387,449,387,449,387,449,387,449,387,449,387,449,1264,449,387,449,387,449,387,449,387,449,387,449,387,449,1264,449,387,449,387,449,1264,449,1264,449,387,449,387,449,387,449,387,449,387,449,387,449,387,449,387,449,387,449,1264,449,387,449,1264,449,387,449,387,449,1264,449,1264,449,387,449,1264,449,387,449,387,449,387,449,387,449,387,449};
static const uint16_t kTvbgExt893[] = {3547,1615,510,329,510,1199,510,329,510,329,510,329,510,329,510,329,510,329,510,329,510,329,510,329,510,329,510,329,510,1199,510,329,510,329,510,329,510,329,510,329,510,329,510,1199,510,329,510,329,510,1199,510,329,510,329,510,329,510,329,510,329,510,329,510,329,510,329,510,1199,510,329,510,1199,510,1199,510,1199,510,1199,510,329,510,329,510,1199,510,329,510,1199,510,1199,510,329,510,1199,510,329,510,1199,510};
static const uint16_t kTvbgExt894[] = {3694,1486,584,283,584,1154,584,283,584,283,584,283,584,283,584,283,584,283,584,283,584,283,584,283,584,283,584,283,584,1154,584,283,584,283,584,283,584,283,584,283,584,283,584,283,584,1154,584,283,584,1154,584,283,584,283,584,283,584,283,584,283,584,283,584,283,584,283,584,1154,584,283,584,1154,584,1154,584,1154,584,1154,584,283,584,283,584,1154,584,283,584,1154,584,1154,584,1154,584,283,584,283,584,1154,575};
static const uint16_t kTvbgExt895[] = {3437,1641,477,345,477,1197,477,345,477,345,477,345,477,345,477,345,477,345,477,345,477,345,477,345,477,345,477,345,477,1197,477,345,477,345,477,345,477,345,477,345,477,345,477,1197,477,1197,477,345,477,1197,477,345,477,345,477,345,477,345,477,345,477,345,477,345,477,345,477,1197,477,345,477,1197,477,1197,477,1197,477,1197,477,345,477,345,477,1197,477,345,477,1197,477,1197,477,345,477,345,477,345,477,1197,475};
static const uint16_t kTvbgExt896[] = {3454,1750,414,461,414,1338,414,461,414,461,414,461,414,461,414,461,414,461,414,461,414,461,414,461,414,461,414,461,414,1338,414,461,414,461,414,461,414,461,414,461,414,461,414,461,414,461,414,461,414,1338,414,461,414,461,414,461,414,461,414,461,414,461,414,461,414,461,414,1338,414,461,414,1338,414,1338,414,1338,414,1338,414,461,414,461,414,1338,414,461,414,1338,414,1338,414,1338,414,1338,414,461,414,1338,415};
static const uint16_t kTvbgExt897[] = {3571,1634,497,366,497,1239,497,366,497,366,497,366,497,366,497,366,497,366,497,366,497,366,497,366,497,366,497,366,497,1239,497,366,497,366,497,366,497,366,497,366,497,366,497,366,497,366,497,366,497,1239,497,366,497,366,497,366,497,366,497,366,497,366,497,366,497,366,497,1239,497,366,497,1239,497,1239,497,1239,497,1239,497,366,497,366,497,1239,497,366,497,1239,497,1239,497,1239,497,1239,497,366,497,1239,479};
static const uint16_t kTvbgExt898[] = {3462,1766,416,463,416,1344,416,463,416,463,416,463,416,463,416,463,416,463,416,463,416,463,416,463,416,463,416,463,416,1344,416,463,416,463,416,463,416,463,416,463,416,463,416,1344,416,1344,416,463,416,1344,416,463,416,463,416,463,416,463,416,463,416,463,416,463,416,463,416,1344,416,463,416,1344,416,1344,416,1344,416,1344,416,463,416,463,416,1344,416,463,416,1344,416,1344,416,463,416,463,416,463,416,1344,417};
static const uint16_t kTvbgExt899[] = {4000,1600,400,400,400,1200,400,400,400,400,400,400,400,400,400,400,400,400,400,400,400,400,400,400,400,400,400,400,400,1200,400,400,400,400,400,400,400,400,400,400,400,400,400,1200,400,400,400,400,400,1200,400,400,400,400,400,400,400,400,400,400,400,400,400,400,400,400,400,1200,400,400,400,1200,400,1200,400,1200,400,1200,400,400,400,400,400,1200,400,400,400,1200,400,1200,400,400,400,1200,400,400,400,1200,400};
static const uint16_t kTvbgExt900[] = {3599,3147,1038,643,1038,2338,1038,643,1038,643,1038,643,1038,643,1038,643,1038,643,1038,643,1038,643,1038,2338,1038,2338,1038,643,1038,2338,1038,2338,1038,2338,1038,2338,1038,2338,1038,2338,1038,2338,1038,2338,1038,643,1026};
static const uint16_t kTvbgExt901[] = {3502,1758,444,427,444,1295,444,427,444,427,444,427,444,427,444,427,444,427,444,427,444,427,444,427,444,427,444,427,444,1295,444,427,444,427,444,427,444,427,444,427,444,427,444,1295,444,427,444,427,444,1295,444,427,444,427,444,427,444,427,444,427,444,427,444,427,444,427,444,1295,444,427,444,1295,444,1295,444,1295,444,1295,444,427,444,427,444,1295,444,427,444,1295,444,1295,444,427,444,1295,444,427,444,1295,458};
static const uint16_t kTvbgExt902[] = {3640,1585,508,358,508,1243,508,358,508,358,508,358,508,358,508,358,508,358,508,358,508,358,508,358,508,358,508,358,508,1243,508,358,508,358,508,358,508,358,508,358,508,358,508,1243,508,358,508,358,508,1243,508,358,508,358,508,358,508,358,508,358,508,358,508,358,508,358,508,1243,508,358,508,1243,508,1243,508,1243,508,1243,508,358,508,358,508,1243,508,358,508,1243,508,1243,508,358,508,1243,508,358,508,1243,473};
static const uint16_t kTvbgExt903[] = {300,4124,300,1583,300,3271,300,1583,300,1583,300,1583,300,1583,300,1583,300,1583,300,1583,300,1583,300,3271,300,3271,300,1583,300,3271,300,3271,300,3271,300,3271,300,3271,300,3271,300,3271,300,3271,300,1583,300};
static const uint16_t kTvbgExt904[] = {3676,3615,916,884,916,2714,916,884,916,884,916,884,916,884,916,884,916,884,916,884,916,884,916,2714,916,2714,916,884,916,2714,916,2714,916,2714,916,2714,916,2714,916,2714,916,2714,916,2714,916,884,916};
static const uint16_t kTvbgExt905[] = {834,5206,834,2179,834,2179,834,2179,834,5206,834,2179,834,5206,834,5206,834,5206,834,2179,832};
static const uint16_t kTvbgExt906[] = {9000,4500,540,580,540,580,540,580,540,580,540,580,540,580,540,580,540,580,540,1700,540,580,540,580,540,1700,540,1700,540,1700,540,1700,540,1700,540,580,540,1700,540,580,540,1700,540,580,540,580,540,580,540,580,540,1700,540,580,540,1700,540,580,540,1700,540,1700,540,1700,540,1700,540};
static const uint16_t kTvbgExt907[] = {9015,4539,559,567,559,567,559,567,559,1679,559,567,559,567,559,567,559,567,559,1679,559,1679,559,1679,559,567,559,1679,559,1679,559,1679,559,1679,559,567,559,567,559,567,559,567,559,567,559,567,559,567,559,567,559,1679,559,1679,559,1679,559,1679,559,1679,559,1679,559,1679,559,1679,537};
static const uint16_t kTvbgExt908[] = {2666,889,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444,444};
static const uint16_t kTvbgExt909[] = {312,1788,312,737,312,737,312,737,312,737,312,1788,312,737,312,737,312,1788,312,737,312,1788,312,1788,312,1788,312,737,312,1788,300};
static const uint16_t kTvbgExt910[] = {3535,3447,897,836,897,836,897,836,897,2569,897,836,897,2569,897,836,897,836,897,836,897,836,897,836,897,2569,897,2569,897,2569,897,2569,897,836,897,2569,897,836,897,2569,897,2569,897,2569,897,2569,897,2569,897,836,889};
static const uint16_t kTvbgExt911[] = {9001,4394,609,495,609,495,609,495,609,495,609,495,609,495,609,1623,609,495,609,1623,609,1623,609,1623,609,1623,609,495,609,1623,609,495,609,495,609,1623,609,1623,609,495,609,495,609,495,609,495,609,495,609,495,609,495,609,495,609,1623,609,1623,609,1623,609,1623,609,1623,609,1623,609};
static const uint16_t kTvbgExt912[] = {2649,775,434,400,434,400,434,400,434,400,434,400,434,400,434,400,434,400,434,400,434,400,434,400,434,400,434,400,434,400,434,400,434,400,434,400,434,400,434,400,434,400,434,400};
static const uint16_t kTvbgExt913[] = {864,864,864,864,864,864,864,864,864,864,864,864,864,864,864,864,864,864,864,864,864,864,864,864,864,864};
static const uint16_t kTvbgExt914[] = {8532,4175,568,493,568,1546,568,493,568,1546,568,493,568,1546,568,493,568,1546,568,1546,568,493,568,1546,568,493,568,1546,568,493,568,1546,568,493,568,493,568,493,568,1546,568,1546,568,1546,568,493,568,493,568,493,568,1546,568,1546,568,493,568,493,568,493,568,1546,568,1546,568,1546,548};
static const uint16_t kTvbgExt915[] = {8500,4100,500,1500,500,500,500,1500,500,500,500,500,500,1500,500,500,500,1500,500,500,500,1500,500,500,500,1500,500,1500,500,500,500,1500,500,500,500,500,500,500,500,1500,500,1500,500,1500,500,500,500,500,500,500,500,1500,500,1500,500,500,500,500,500,500,500,1500,500,1500,500,1500,500};
static const uint16_t kTvbgExt916[] = {8500,4100,500,1500,500,500,500,1500,500,500,500,500,500,1500,500,500,500,1500,500,500,500,1500,500,500,500,1500,500,1500,500,500,500,1500,500,500,500,1500,500,1500,500,500,500,1500,500,1500,500,500,500,500,500,500,500,500,500,500,500,1500,500,500,500,500,500,1500,500,1500,500,1500,500};
static const uint16_t kTvbgExt917[] = {556,1957,556,1957,556,4502,556,4502,556,1957,556,1957,556,1957,556,4502,556,4502,556,4502,556,1957,556,4502,556};
static const uint16_t kTvbgExt918[] = {17355,3978,429,2031,429,2031,429,2031,429,2031,429,1048,429,1048,429,2031,429,2031,429,2031,429,1048,429,2031,429,1048,429,1048,429,1048,429,1048,429,1048,429,2031,429,2031,429,1048,429,1048,429,1048,429,2031,429,1048,429,2031,897};
static const uint16_t kTvbgExt919[] = {3940,4047,448,2048,448,2048,448,2048,448,1049,448,1049,448,1049,448,2048,448,1049,448,2048,448,1049,448,2048,448,1049,448,1049,448,1049,448,1049,448,2048,448,2048,448,2048,448,1049,448,2048,448,1049,448,2048,448,1049,448,2048,446};
static const uint16_t kTvbgExt920[] = {4037,3949,542,955,542,1952,542,1952,542,1952,542,955,542,955,542,1952,542,955,542,1952,542,955,542,1952,542,955,542,1952,542,955,542,955,542,955,542,1952,542,1952,542,955,542,1952,542,955,542,1952,542,955,542,1952,540};
static const uint16_t kTvbgExt921[] = {3555,3194,1019,667,1019,2353,1019,667,1019,667,1019,667,1019,667,1019,667,1019,667,1019,667,1019,667,1019,2353,1019,2353,1019,667,1019,2353,1019,2353,1019,2353,1019,2353,1019,2353,1019,2353,1019,2353,1019,2353,1019,667,1029};
static const uint16_t kTvbgExt922[] = {274,7206,274,4714,274,7206,274,7206,274,7206,274,7206,274,4714,274,4714,274,4714,274,4714,274,4714,272};
static const uint16_t kTvbgExt923[] = {4562,4408,619,476,619,1605,619,1605,619,1605,619,476,619,476,619,476,619,476,619,476,619,1605,619,1605,619,1605,619,476,619,476,619,476,619,476,619,476,619,476,619,1605,619,476,619,1605,619,476,619,476,619,476,619,1605,619,1605,619,476,619,1605,619,476,619,1605,619,1605,619,1605,619};
static const uint16_t kTvbgExt924[] = {39,5721,39,5721,39,8602,39,8602,39,8602,39,5721,39,8602,39,8602,39,8602,39,5721,39,8602,39};
static const uint16_t kTvbgExt925[] = {479,2046,479,2046,479,2046,479,2046,479,2046,479,2046,479,2046,479,4573,479,4573,479,4573,479,2046,479,4573,479};
static const uint16_t kTvbgExt926[] = {522,5080,522,5080,522,464,522,5080,522,464,522,5080,522,5080,522,464,522,5080,522,5080,522,464,522,5080,522,5080,522,5080,522,464,522};
static const uint16_t kTvbgExt927[] = {4575,4440,634,1612,634,489,634,1612,634,489,634,489,634,489,634,489,634,489,634,1612,634,489,634,1612,634,489,634,489,634,489,634,489,634,489,634,489,634,489,634,489,634,1612,634,489,634,489,634,1612,634,489,634,1612,634,1612,634,1612,634,489,634,1612,634,1612,634,489,634,1612,637};
static const uint16_t kTvbgExt928[] = {4538,4672,512,1727,512,1727,512,1727,512,628,512,628,512,628,512,628,512,628,512,1727,512,1727,512,1727,512,628,512,628,512,628,512,628,512,628,512,628,512,1727,512,628,512,628,512,628,512,628,512,628,512,628,512,1727,512,628,512,1727,512,1727,512,1727,512,1727,512,1727,512,1727,512};
static const uint16_t kTvbgExt929[] = {4631,4407,634,1587,634,1587,634,1587,634,495,634,495,634,495,634,495,634,495,634,1587,634,1587,634,1587,634,495,634,495,634,495,634,495,634,495,634,495,634,1587,634,495,634,495,634,495,634,495,634,495,634,495,634,1587,634,495,634,1587,634,1587,634,1587,634,1587,634,1587,634,1587,635};
static const uint16_t kTvbgExt930[] = {4674,4703,573,1663,573,1663,573,1663,573,534,573,534,573,534,573,534,573,534,573,1663,573,1663,573,1663,573,534,573,534,573,534,573,534,573,534,573,534,573,1663,573,534,573,534,573,534,573,534,573,534,573,534,573,1663,573,534,573,1663,573,1663,573,1663,573,1663,573,1663,573,1663,556};
static const uint16_t kTvbgExt931[] = {4633,4321,712,1520,712,1520,712,1520,712,398,712,398,712,398,712,398,712,398,712,1520,712,1520,712,1520,712,398,712,398,712,398,712,398,712,398,712,398,712,1520,712,398,712,398,712,398,712,398,712,398,712,398,712,1520,712,398,712,1520,712,1520,712,1520,712,1520,712,1520,712,1520,704};
static const uint16_t kTvbgExt932[] = {9113,4348,689,434,689,1550,689,1550,689,434,689,434,689,1550,689,1550,689,434,689,434,689,434,689,434,689,434,689,434,689,1550,689,434,689,434,689,1550,689,1550,689,434,689,434,689,1550,689,1550,689,1550,689,1550,689,1550,689,1550,689,1550,689,434,689,434,689,434,689,1550,689,434,689,434,689,1550,689,434,689,1550,689,1550,689,1550,689,434,689,1550,689,1550,689,434,690};
static const uint16_t kTvbgExt933[] = {4598,4358,657,1574,657,454,657,454,657,1574,657,454,657,454,657,454,657,454,657,1574,657,454,657,454,657,1574,657,454,657,454,657,454,657,454,657,454,657,1574,657,454,657,454,657,454,657,454,657,454,657,454,657,1574,657,454,657,1574,657,1574,657,1574,657,1574,657,1574,657,1574,652};
static const uint16_t kTvbgExt934[] = {9078,4380,651,460,651,460,651,460,651,460,651,460,651,460,651,460,651,460,651,1587,651,1587,651,1587,651,1587,651,1587,651,1587,651,1587,651,1587,651,1587,651,1587,651,1587,651,1587,651,460,651,460,651,460,651,460,651,460,651,460,651,460,651,460,651,1587,651,1587,651,1587,651,1587,663};
static const uint16_t kTvbgExt935[] = {4601,4357,659,1576,659,452,659,1576,659,452,659,452,659,452,659,452,659,452,659,1576,659,452,659,1576,659,452,659,452,659,452,659,452,659,452,659,452,659,1576,659,452,659,452,659,452,659,452,659,452,659,452,659,1576,659,452,659,1576,659,1576,659,1576,659,1576,659,1576,659,1576,651};
static const uint16_t kTvbgExt936[] = {4909,4320,818,1425,818,1425,818,1425,818,325,818,325,818,325,818,325,818,325,818,1425,818,1425,818,1425,818,325,818,325,818,325,818,325,818,325,818,325,818,1425,818,325,818,325,818,325,818,325,818,325,818,325,818,1425,818,325,818,1425,818,1425,818,1425,818,1425,818,1425,818,1425,774};
static const uint16_t kTvbgExt937[] = {9070,4415,627,501,627,501,627,501,627,501,627,501,627,501,627,501,627,501,627,1621,627,1621,627,1621,627,1621,627,1621,627,1621,627,1621,627,1621,627,501,627,1621,627,501,627,501,627,501,627,501,627,501,627,501,627,1621,627,501,627,1621,627,1621,627,1621,627,1621,627,1621,627,1621,639};
static const uint16_t kTvbgExt938[] = {9039,4416,615,500,615,500,615,500,615,500,615,500,615,500,615,1631,615,500,615,1631,615,1631,615,1631,615,1631,615,1631,615,1631,615,500,615,1631,615,500,615,500,615,500,615,500,615,500,615,500,615,500,615,500,615,1631,615,1631,615,1631,615,1631,615,1631,615,1631,615,1631,615,1631,624};
static const uint16_t kTvbgExt939[] = {9124,4313,689,1519,689,407,689,1519,689,407,689,1519,689,407,689,407,689,407,689,407,689,1519,689,407,689,1519,689,407,689,1519,689,1519,689,1519,689,407,689,1519,689,407,689,1519,689,407,689,407,689,407,689,407,689,1519,689,407,689,1519,689,407,689,1519,689,1519,689,1519,689,1519,686};
static const uint16_t kTvbgExt940[] = {78,13417,553,1695,553,571,553,571,553,571,553,1695,553,1695,553,571,553,571,553,571,553,1695,553,1695,553,1695,553,571,553,571,553,1695,553,1695,553,1695,553,1695,553,571,553,1695,553,1695,553,571,553,1695,553,571,553,571,553,571,553,1695,553,571,553,571,553,1695,553,571,553,1695,553};
static const uint16_t kTvbgExt941[] = {9100,4400,690,1560,690,440,690,440,690,440,690,1560,690,1560,690,440,690,440,690,440,690,1560,690,1560,690,1560,690,440,690,440,690,1560,690,1560,690,1560,690,1560,690,440,690,1560,690,1560,690,440,690,1560,690,440,690,440,690,440,690,1560,690,440,690,440,690,1560,690,440,690,1560,690};
static const uint16_t kTvbgExt942[] = {9135,4411,646,487,646,487,646,487,646,1575,646,1575,646,1575,646,487,646,487,646,1575,646,1575,646,1575,646,487,646,487,646,487,646,1575,646,1575,646,487,646,1575,646,487,646,487,646,1575,646,487,646,487,646,487,646,1575,646,487,646,1575,646,1575,646,487,646,1575,646,1575,646,1575,657};
static const uint16_t kTvbgExt943[] = {9065,4400,621,1623,621,500,621,500,621,500,621,1623,621,1623,621,500,621,500,621,500,621,1623,621,1623,621,1623,621,500,621,500,621,1623,621,1623,621,1623,621,1623,621,500,621,1623,621,1623,621,500,621,1623,621,500,621,500,621,500,621,1623,621,500,621,500,621,1623,621,500,621,1623,639};
static const uint16_t kTvbgExt944[] = {9085,4428,617,507,617,507,617,507,617,1637,617,1637,617,1637,617,507,617,507,617,1637,617,1637,617,1637,617,507,617,507,617,507,617,1637,617,1637,617,507,617,1637,617,507,617,507,617,1637,617,507,617,507,617,507,617,1637,617,507,617,1637,617,1637,617,507,617,1637,617,1637,617,1637,652};
static const uint16_t kTvbgExt945[] = {1080,680,1060,780,1060,780,1060,780,1060,780,1060,780,1060,780,1060,780,1060,780,1080,680,1080,680,1060,780,1060,780};
static const uint16_t kTvbgExt946[] = {3426,3260,904,2455,904,2455,904,766,904,2455,904,2455,904,2455,904,2455,904,2455,904,766,904,766,904,766,904,766,904,766,904,2455,904,766,904,766,904,766,904,766,904,766,904,2455,904,2455,904,2455,897};
static const uint16_t kTvbgExt947[] = {3427,3327,874,2506,874,2506,874,812,874,2506,874,2506,874,2506,874,2506,874,2506,874,812,874,812,874,812,874,812,874,812,874,2506,874,812,874,812,874,812,874,812,874,812,874,2506,874,2506,874,2506,874};
static const uint16_t kTvbgExt948[] = {832,846,832,846,832,846,832,846,832,846,832,846,832,846,832,846,832,846,832,846,832,846,832,846,832,846,832,846};
static const uint16_t kTvbgExt949[] = {39,2032,39,996,39,996,39,996,39,996,39,996,39,2032,39,2032,39,996,39,2032,39,996,39,996,39,996,39,2032,39,996,39};
static const uint16_t kTvbgExt950[] = {455,1656,455,1656,455,599,455,599,455,599,455,1656,455,599,455,599,455,1656,455,599,455,1656,455,1656,455,1656,455,599,455,1656,440};
static const uint16_t kTvbgExt951[] = {498,1610,498,1610,498,565,498,565,498,565,498,565,498,1610,498,1610,498,565,498,1610,498,565,498,565,498,565,498,1610,498,565,498};
static const uint16_t kTvbgExt952[] = {431,1665,431,1665,431,625,431,625,431,625,431,625,431,1665,431,1665,431,625,431,1665,431,625,431,625,431,625,431,1665,431,625,431};
static const uint16_t kTvbgExt953[] = {351,1650,351,635,351,635,351,635,351,635,351,635,351,1650,351,1650,351,635,351,1650,351,635,351,635,351,635,351,1650,351,635,350};
static const uint16_t kTvbgExt954[] = {320,1650,320,650,320,650,320,650,320,650,320,650,320,1650,320,1650,320,650,320,1650,320,650,320,650,320,650,320,1650,320,650,321};
static const uint16_t kTvbgExt955[] = {9074,4430,605,1644,605,518,605,518,605,518,605,518,605,518,605,518,605,1644,605,1644,605,1644,605,518,605,1644,605,1644,605,1644,605,1644,605,518,605,518,605,518,605,518,605,518,605,518,605,518,605,518,605,518,605,1644,605,1644,605,1644,605,1644,605,1644,605,1644,605,1644,605,1644,610};
static const uint16_t kTvbgExt956[] = {612,2576,580,460,580,460,580,460,580,460,580,460,580,460,580,460,580,460,580,460,580,460};
static const uint16_t kTvbgExt957[] = {2719,780,485,379,485,379,485,379,485,379,485,379,485,379,485,379,485,379,485,379,485,379,485,379,485,379,485,379,485,379,485,379,485,379,485,379,485,379,485,379,485,379,485,379,485,379,485,379,485,379,485,379};
static const uint16_t kTvbgExt958[] = {2392,566,1204,571,612,571,1204,571,612,571,1204,571,612,571,612,571,1204,571,612,571,612,571,612,571,612,571};
static const uint16_t kTvbgExt959[] = {2400,600,1200,600,600,600,1200,600,600,600,1200,600,600,600,600,600,600,600,600,600,1200,600,1200,600,600,600,600,600};
static const uint16_t kTvbgExt960[] = {2468,495,1273,497,674,497,1273,497,674,497,1273,497,674,497,674,497,1273,497,674,497,674,497,674,497,674,497};
static const uint16_t kTvbgExt961[] = {2461,555,1243,554,643,554,1243,554,643,554,1243,554,643,554,643,554,643,554,1243,554,643,554,643,554,644};
static const uint16_t kTvbgExt962[] = {2361,636,1163,638,563,638,1163,638,563,638,1163,638,563,638,563,638,1163,638,563,638,563,638,563,638,562};
static const uint16_t kTvbgExt963[] = {2356,634,1161,634,563,634,1161,634,563,634,1161,634,563,634,563,634,1161,634,563,634,563,634,563,634,563};
static const uint16_t kTvbgExt964[] = {2418,563,603,563,1202,563,603,563,1202,563,1202,563,1202,563,603,563,1202,563,603,563,603,563,603,563,603};
static const uint16_t kTvbgExt965[] = {2400,600,600,600,1200,600,1200,600,1200,600,600,600,1200,600,600,600,600,600,600,600,600,600,600,600,1200,600};
static const uint16_t kTvbgExt966[] = {2400,600,600,600,1200,600,1200,600,1200,600,600,600,1200,600,600,600,1200,600,600,600,600,600,600,600,1200};
static const uint16_t kTvbgExt967[] = {2400,600,600,600,1200,600,1200,600,1200,600,600,600,1200,600,600,600,600,600,1200,600,1200,600,1200,600,600,600};
static const uint16_t kTvbgExt968[] = {2400,600,600,600,1200,600,1200,600,1200,600,600,600,1200,600,600,600,600,600,1200,600,600,600,1200,600,1200,600,1200,600,600,600,600,600,1200,600,600,600,1200,600,1200,600,1200};
static const uint16_t kTvbgExt969[] = {2400,600,600,600,1200,600,1200,600,1200,600,600,600,1200,600,600,600,600,600,1200,600,600,600,1200,600,1200,600,1200,600,600,600,600,600,1200,600,600,600,600,600,1200,600,600};
static const uint16_t kTvbgExt970[] = {2465,550,609,579,1219,579,1219,579,1219,579,609,579,1219,579,609,579,1219,579,1219,579,1219,579,1219,579,609};
static const uint16_t kTvbgExt971[] = {2400,600,600,600,1200,600,1200,600,1200,600,600,600,1200,600,600,600,600,600,600,600,600,600,600,600,600};
static const uint16_t kTvbgExt972[] = {2400,600,600,600,1200,600,1200,600,1200,600,600,600,1200,600,600,600,1200,600,600,600,1200,600,1200,600,600};
static const uint16_t kTvbgExt973[] = {2400,600,600,600,1200,600,1200,600,1200,600,600,600,1200,600,600,600,1200,600,600,600,600,600,600,600,600};
static const uint16_t kTvbgExt974[] = {2400,600,600,600,1200,600,1200,600,1200,600,600,600,1200,600,600,600,1200,600,1200,600,600,600,1200,600,600};
static const uint16_t kTvbgExt975[] = {2400,600,600,600,1200,600,1200,600,1200,600,600,600,1200,600,600,600,1200,600,600,600,600,600,1200,600,1200,600,1200,600,600,600,1200,600,600,600,600,600,1200,600,600,600,600};
static const uint16_t kTvbgExt976[] = {2400,600,600,600,1200,600,1200,600,1200,600,600,600,1200,600,600,600,1200,600,600,600,600,600,1200,600,1200,600,1200,600,600,600,1200,600,600,600,600,600,1200,600,1200,600,600};
static const uint16_t kTvbgExt977[] = {2447,536,1243,551,643,551,1243,551,643,551,1243,551,643,551,643,551,1243,551,643,551,643,551,643,551,643,551};
static const uint16_t kTvbgExt978[] = {2478,476,1276,513,660,513,1276,513,660,513,1276,513,660,513,660,513,1276,513,660,513,660,513,660,513,660,513};
static const uint16_t kTvbgExt979[] = {2496,473,1312,473,717,473,1312,473,717,473,1312,473,717,473,717,473,717,473,1312,473,717,473,1312,473,1312,473,1312,473,717,473,717,473,1312,473,717,473,717,473,1312,473,717,473};
static const uint16_t kTvbgExt980[] = {2530,480,1300,500,700,500,1300,500,700,500,1300,500,700,500,700,500,700,500,700,500,700,500,700,500,1300,500};
static const uint16_t kTvbgExt981[] = {2392,593,1202,575,609,575,1202,575,609,575,1202,575,609,575,609,575,609,575,609,575,609,575,609,575,1202,575};
static const uint16_t kTvbgExt982[] = {9157,4384,655,461,655,461,655,1598,655,461,655,461,655,461,655,1598,655,461,655,1598,655,1598,655,461,655,1598,655,1598,655,1598,655,461,655,1598,655,461,655,1598,655,461,655,461,655,1598,655,461,655,461,655,461,655,1598,655,461,655,1598,655,1598,655,461,655,1598,655,1598,655,1598,641};
static const uint16_t kTvbgExt983[] = {9070,4413,629,498,629,1602,629,498,629,498,629,498,629,498,629,1602,629,498,629,1602,629,498,629,1602,629,1602,629,1602,629,1602,629,498,629,1602,629,498,629,1602,629,498,629,498,629,1602,629,498,629,498,629,498,629,1602,629,498,629,1602,629,1602,629,498,629,1602,629,1602,629,1602,620};
static const uint16_t kTvbgExt984[] = {2501,517,1231,563,634,563,1231,563,634,563,1231,563,634,563,634,563,634,563,1231,563,634,563,1231,563,1231,563,1231,563,634,563,634,563,1231,563,634,563,634,563,1231,563,634,563};
static const uint16_t kTvbgExt985[] = {2481,515,1288,500,698,500,1288,500,698,500,1288,500,698,500,698,500,1288,500,1288,500,698,500,1288,500,698,500};
static const uint16_t kTvbgExt986[] = {2503,486,1311,478,714,478,1311,478,714,478,1311,478,714,478,714,478,1311,478,1311,478,714,478,1311,478,714,478};
static const uint16_t kTvbgExt987[] = {2533,464,1322,491,721,491,1322,491,721,491,1322,491,721,491,721,491,1322,491,1322,491,721,491,1322,491,709};
static const uint16_t kTvbgExt988[] = {1833,861,897,786,429,786,897,786,429,786,897,786,429,786,429,786,897,786,429,786,429,786,429,786,429};
static const uint16_t kTvbgExt989[] = {2400,600,600,600,1200,600,1200,600,1200,600,600,600,1200,600,600,600,1200,600,1200,600,1200,600,600,600,1200,600,1200,600,600,600,1200,600};
static const uint16_t kTvbgExt990[] = {2400,600,1200,600,1200,600,1200,600,1200,600,600,600,1200,600,600,600,1200,600,1200,600,1200,600,600,600,1200,600,1200,600,600,600,1200,600};
static const uint16_t kTvbgExt991[] = {2550,350,1325,475,750,475,1325,475,750,475,1325,475,750,475,750,475,750,475,1325,475,750,475,750,475,700};
static const uint16_t kTvbgExt992[] = {2366,625,1172,617,583,617,1172,617,583,617,1172,617,583,617,583,617,583,617,1172,617,583,617,1172,617,1172,617,1172,617,583,617,583,617,1172,617,583,617,583,617,1172,617,584};
static const uint16_t kTvbgExt993[] = {2400,600,1200,600,600,600,1200,600,600,600,1200,600,600,600,600,600,600,600,1200,600,600,600,1200,600,1200,600,1200,600,600,600,600,600,1200,600,600,600,600,600,1200,600,600,600};
static const uint16_t kTvbgExt994[] = {2511,497,1293,498,697,498,1293,498,697,498,1293,498,697,498,697,498,697,498,1293,498,697,498,1293,498,1293,498,1293,498,697,498,697,498,1293,498,697,498,697,498,1293,498,697,498};
static const uint16_t kTvbgExt995[] = {2474,532,1266,534,666,534,1266,534,666,534,1266,534,666,534,666,534,666,534,1266,534,1266,534,666,534,665};
static const uint16_t kTvbgExt996[] = {2369,627,1173,626,569,626,1173,626,569,626,1173,626,569,626,569,626,569,626,1173,626,1173,626,569,626,569,626};
static const uint16_t kTvbgExt997[] = {2400,600,1200,600,1200,600,1200,600,1200,600,600,600,1200,600,600,600,600,600,1200,600,600,600,600,600,600,600};
static const uint16_t kTvbgExt998[] = {2400,600,1200,600,600,600,1200,600,600,600,1200,600,600,600,600,600,600,600,1200,600,600,600,600,600,600,600};
static const uint16_t kTvbgExt999[] = {1024,3072,1024,3072,1024,3072,1024,3072,1024,3072,1024,3072,1024,3072,1024,3072,1024,3072,1024,3072,1024,3072,1024,3072,1024,3072,1024,3072,1024,3072,1024,3072,1024,3072,1024,2048,1024,3072,1024,2048,1024,3072,1024,2048,1024,2048,1024,3072,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024};
static const uint16_t kTvbgExt1000[] = {1024,3072,1024,3072,1024,3072,1024,3072,1024,3072,1024,3072,1024,3072,1024,3072,1024,3072,1024,3072,1024,3072,1024,3072,1024,3072,1024,3072,1024,3072,1024,3072,1024,3072,1024,2048,1024,3072,1024,2048,1024,3072,1024,2048,1024,2048,1024,3072,1024,3072,1024,2048,1024,3072,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024};
static const uint16_t kTvbgExt1001[] = {2473,609,1215,609,619,609,1215,609,619,609,1215,609,619,609,619,609,1215,609,1215,609,619,609,1215,609,619};
static const uint16_t kTvbgExt1002[] = {2450,525,1253,525,651,525,1253,525,651,525,1253,525,651,525,651,525,1253,525,1253,525,651,525,1253,525,651};
static const uint16_t kTvbgExt1003[] = {2436,581,1207,591,608,591,1207,591,608,591,1207,591,608,591,608,591,1207,591,1207,591,608,591,1207,591,608,591};
static const uint16_t kTvbgExt1004[] = {2400,600,1200,600,600,600,1200,600,600,600,1200,600,600,600,600,600,1200,600,1200,600,600,600,1200,600,600,600};
static const uint16_t kTvbgExt1005[] = {2456,512,1269,528,677,528,1269,528,677,528,1269,528,677,528,677,528,677,528,1269,528,677,528,1269,528,1269,528,1269,528,1269,528,677,528,677,528,1269,528,677,528,1269,528,677,528};
static const uint16_t kTvbgExt1006[] = {2389,595,1189,616,592,616,1189,616,592,616,1189,616,592,616,592,616,592,616,1189,616,592,616,1189,616,1189,616,1189,616,1189,616,592,616,592,616,1189,616,592,616,1189,616,592,616};
static const uint16_t kTvbgExt1007[] = {2400,600,1200,600,600,600,1200,600,600,600,1200,600,600,600,600,600,600,600,1200,600,600,600,1200,600,1200,600,600,600,1200,600,600,600,600,600,600,600,1200,600,1200,600,1200,600};
static const uint16_t kTvbgExt1008[] = {368,320,122,320,122,320,122,485,122,320,122,320,122,320,122,320,122,485,122,485,122,320,122,320,122,485,122,320,122,320,122,320,122,320,122,320,122,320,122,485,122,320,122,320,122,485,122,485,122,320,122,320,122,320,122,320,122,320,122,485,122,485,122,320,122,320,122};
static const uint16_t kTvbgExt1009[] = {9082,4406,630,509,630,1631,630,509,630,509,630,509,630,509,630,509,630,509,630,509,630,1631,630,509,630,509,630,509,630,509,630,509,630,509,630,509,630,1631,630,509,630,1631,630,509,630,509,630,509,630,509,630,1631,630,509,630,1631,630,509,630,1631,630,1631,630,1631,630,1631,629};
static const uint16_t kTvbgExt1010[] = {9067,4382,632,484,632,484,632,484,632,484,632,484,632,484,632,484,632,1613,632,1613,632,1613,632,1613,632,484,632,1613,632,1613,632,1613,632,484,632,484,632,1613,632,1613,632,484,632,1613,632,484,632,484,632,484,632,1613,632,484,632,484,632,1613,632,484,632,1613,632,1613,632,1613,631};
static const uint16_t kTvbgExt1011[] = {8511,4290,563,1585,563,511,563,1585,563,511,563,511,563,1585,563,511,563,1585,563,511,563,1585,563,511,563,1585,563,1585,563,511,563,1585,563,511,563,511,563,511,563,1585,563,1585,563,1585,563,511,563,511,563,511,563,1585,563,1585,563,511,563,511,563,511,563,1585,563,1585,563,1585,563};
static const uint16_t kTvbgExt1012[] = {1024,3072,1024,3072,1024,3072,1024,3072,1024,3072,1024,3072,1024,3072,1024,3072,1024,3072,1024,3072,1024,3072,1024,3072,1024,3072,1024,3072,1024,3072,1024,3072,1024,2048,1024,2048,1024,3072,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,3072,1024,3072,1024,3072,1024,3072,1024,3072,1024,3072,1024,3072,1024,3072,1024,3072,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,3072,1024,3072,1024,3072,1024,3072,1024,3072,1024,3072,1024,3072,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024};
static const uint16_t kTvbgExt1013[] = {3536,1673,423,378,423,1266,423,378,423,378,423,378,423,378,423,378,423,378,423,378,423,378,423,378,423,378,423,378,423,1266,423,378,423,378,423,378,423,378,423,378,423,378,423,378,423,1266,423,378,423,1266,423,378,423,378,423,378,423,378,423,378,423,378,423,378,423,378,423,1266,423,378,423,1266,423,1266,423,1266,423,1266,423,378,423,378,423,1266,423,378,423,1266,423,1266,423,1266,423,378,423,378,423,1266,423};
static const uint16_t kTvbgExt1014[] = {3321,3403,814,882,814,2573,814,882,814,2573,814,882,814,882,814,882,814,2573,814,882,814,2573,814,882,814,882,814,2573,814,882,814,2573,814,882,814,2573,814,2573,814,2573,814,882,814,2573,814,882,814,2573,814,2573,803};
static const uint16_t kTvbgExt1015[] = {429,2098,429,2098,429,2098,429,2098,429,2098,429,2098,429,2098,429,4628,429,4628,429,4628,429,2098,429,4628,429};
static const uint16_t kTvbgExt1016[] = {584,8235,584,5300,584,8235,584,8235,584,8235,584,5300,584,8235,584,8235,584,8235,584,5300,584,8235,601};
static const uint16_t kTvbgExt1017[] = {304,8337,304,5457,304,8337,304,8337,304,8337,304,5457,304,8337,304,8337,304,8337,304,5457,304,8337,303};
static const uint16_t kTvbgExt1018[] = {234,8397,234,5516,234,8397,234,8397,234,8397,234,5516,234,8397,234,8397,234,8397,234,5516,234,8397,234};
static const uint16_t kTvbgExt1019[] = {257,8398,257,5515,257,8398,257,5515,257,8398,257,5515,257,8398,257,8398,257,8398,257,5515,257,8398,257};
static const uint16_t kTvbgExt1020[] = {9070,4416,639,480,639,480,639,1610,639,480,639,1610,639,480,639,480,639,480,639,1610,639,1610,639,480,639,1610,639,480,639,1610,639,1610,639,1610,639,1610,639,480,639,480,639,480,639,480,639,480,639,480,639,480,639,480,639,1610,639,1610,639,1610,639,1610,639,1610,639,1610,639,1610,637};
static const uint16_t kTvbgExt1021[] = {8977,4525,565,560,565,560,565,1685,565,560,565,1685,565,560,565,560,565,560,565,1685,565,1685,565,560,565,1685,565,560,565,1685,565,1685,565,1685,565,1685,565,560,565,560,565,560,565,560,565,560,565,560,565,560,565,560,565,1685,565,1685,565,1685,565,1685,565,1685,565,1685,565,1685,572};
static const uint16_t kTvbgExt1022[] = {9007,4495,557,555,557,1683,557,1683,557,555,557,555,557,555,557,555,557,1683,557,1683,557,1683,557,555,557,1683,557,555,557,1683,557,1683,557,555,557,555,557,1683,557,555,557,1683,557,555,557,555,557,555,557,555,557,1683,557,555,557,1683,557,555,557,1683,557,1683,557,1683,557,1683,546};
static const uint16_t kTvbgExt1023[] = {9000,4500,563,1687,563,562,563,562,563,562,563,562,563,562,563,562,563,562,563,562,563,1687,563,1687,563,1687,563,1687,563,1687,563,1687,563,1687,563,562,563,1687,563,562,563,1687,563,562,563,562,563,562,563,562,563,1687,563,562,563,1687,563,562,563,1687,563,1687,563,1687,563,1687,563};
static const uint16_t kTvbgExt1024[] = {9044,4474,596,534,596,534,596,534,596,534,596,534,596,1663,596,1663,596,534,596,1663,596,534,596,1663,596,1663,596,1663,596,534,596,534,596,1663,596,534,596,534,596,534,596,534,596,534,596,534,596,534,596,534,596,1663,596,1663,596,1663,596,1663,596,1663,596,1663,596,1663,596,1663,596};
static const uint16_t kTvbgExt1025[] = {9086,4423,635,490,635,490,635,490,635,490,635,490,635,490,635,490,635,490,635,1615,635,1615,635,1615,635,1615,635,1615,635,1615,635,1615,635,1615,635,490,635,1615,635,490,635,1615,635,490,635,490,635,490,635,490,635,1615,635,490,635,1615,635,490,635,1615,635,1615,635,1615,635,1615,636};
static const uint16_t kTvbgExt1026[] = {4595,4389,635,1590,635,484,635,1590,635,484,635,484,635,484,635,484,635,484,635,1590,635,484,635,1590,635,484,635,484,635,484,635,484,635,484,635,484,635,1590,635,484,635,484,635,484,635,484,635,484,635,484,635,1590,635,484,635,1590,635,1590,635,1590,635,1590,635,1590,635,1590,645};
static const uint16_t kTvbgExt1027[] = {307,737,307,737,307,737,307,1795,307,737,307,1795,307,1795,307,737,307,737,307,1795,307,1795,307,1795,307,737,307,737,307,737,308};
static const uint16_t kTvbgExt1028[] = {9051,4445,603,512,603,512,603,512,603,512,603,512,603,512,603,512,603,512,603,1640,603,1640,603,1640,603,1640,603,1640,603,512,603,512,603,1640,603,512,603,1640,603,1640,603,1640,603,1640,603,512,603,512,603,512,603,1640,603,512,603,512,603,512,603,512,603,1640,603,1640,603,1640,603};
static const uint16_t kTvbgExt1029[] = {543,1985,543,1985,543,1985,543,1985,543,1985,543,1985,543,1985,543,4505,543,4505,543,4505,543,1985,543,4505,543};
static const uint16_t kTvbgExt1030[] = {511,4548,511,2033,511,4548,511,2033,511,2033,511,2033,511,2033,511,4548,511,4548,511,4548,511,2033,511,4548,502};
static const uint16_t kTvbgExt1031[] = {555,1953,555,4489,555,1953,555,1953,555,1953,555,1953,555,1953,555,4489,555,4489,555,4489,555,1953,555,4489,554};
static const uint16_t kTvbgExt1032[] = {4074,3933,577,1919,577,1919,577,936,577,936,577,936,577,936,577,1919,577,936,577,1919,577,936,577,1919,577,936,577,936,577,936,577,1919,577,1919,577,1919,577,1919,577,936,577,1919,577,936,577,1919,577,936,577,1919,576};
static const uint16_t kTvbgExt1033[] = {9093,4414,649,479,649,1596,649,1596,649,1596,649,479,649,1596,649,1596,649,479,649,479,649,479,649,479,649,479,649,479,649,1596,649,479,649,479,649,479,649,1596,649,479,649,479,649,1596,649,1596,649,1596,649,1596,649,1596,649,1596,649,479,649,479,649,479,649,479,649,479,649,479,649,479,649,479,649,1596,649,1596,649,1596,649,1596,649,1596,649,1596,649,1596,649,1596,649};
static const uint16_t kTvbgExt1034[] = {524,5193,524,5193,524,8056,524,8056,524,8056,524,5193,524,8056,524,8056,524,8056,524,5193,524,8056,524};
static const uint16_t kTvbgExt1035[] = {9081,4390,627,490,627,490,627,490,627,490,627,490,627,1621,627,490,627,490,627,1621,627,1621,627,1621,627,1621,627,1621,627,490,627,1621,627,1621,627,490,627,1621,627,490,627,1621,627,490,627,490,627,490,627,490,627,1621,627,490,627,1621,627,490,627,1621,627,1621,627,1621,627,1621,626};
static const uint16_t kTvbgExt1036[] = {8953,4595,555,571,555,571,555,1722,555,571,555,571,555,571,555,571,555,571,555,1722,555,1722,555,1722,555,1722,555,1722,555,1722,555,1722,555,1722,555,571,555,1722,555,571,555,1722,555,571,555,571,555,571,555,571,555,1722,555,571,555,1722,555,571,555,1722,555,1722,555,1722,555,1722,551};
static const uint16_t kTvbgExt1037[] = {9097,4500,612,525,612,525,612,1637,612,525,612,525,612,525,612,525,612,525,612,1637,612,1637,612,1637,612,1637,612,1637,612,1637,612,1637,612,1637,612,525,612,1637,612,525,612,1637,612,525,612,525,612,525,612,525,612,1637,612,525,612,1637,612,525,612,1637,612,1637,612,1637,612,1637,607};
static const uint16_t kTvbgExt1038[] = {9027,4629,588,563,588,563,588,563,588,563,588,563,588,563,588,1667,588,563,588,1667,588,1667,588,1667,588,1667,588,1667,588,1667,588,563,588,1667,588,563,588,1667,588,563,588,563,588,1667,588,563,588,563,588,563,588,1667,588,563,588,1667,588,1667,588,563,588,1667,588,1667,588,1667,548};
static const uint16_t kTvbgExt1039[] = {9100,4397,664,460,664,460,664,460,664,460,664,460,664,460,664,1585,664,460,664,1585,664,1585,664,1585,664,1585,664,1585,664,1585,664,460,664,1585,664,460,664,1585,664,460,664,460,664,1585,664,460,664,460,664,460,664,1585,664,460,664,1585,664,1585,664,460,664,1585,664,1585,664,1585,664};
static const uint16_t kTvbgExt1040[] = {9096,4340,686,1552,686,433,686,1552,686,433,686,433,686,433,686,1552,686,433,686,433,686,1552,686,433,686,1552,686,1552,686,1552,686,433,686,1552,686,433,686,1552,686,433,686,433,686,1552,686,433,686,433,686,433,686,1552,686,433,686,1552,686,1552,686,433,686,1552,686,1552,686,1552,676};
static const uint16_t kTvbgExt1041[] = {8991,4371,606,498,606,498,606,498,606,498,606,498,606,498,606,1622,606,498,606,498,606,1622,606,1622,606,1622,606,1622,606,1622,606,498,606,1622,606,498,606,1622,606,498,606,498,606,1622,606,498,606,498,606,498,606,1622,606,498,606,1622,606,1622,606,498,606,1622,606,1622,606,1622,590};
static const uint16_t kTvbgExt1042[] = {9200,4000,800,400,800,400,800,400,800,400,800,400,800,400,800,1600,800,400,800,1600,800,1600,800,1600,800,1600,800,1600,800,1600,800,400,800,1600,800,400,800,1600,800,400,800,400,800,1600,800,400,800,400,800,400,800,1600,800,400,800,1600,800,1600,800,400,800,1600,800,1600,800,1600,800};
static const uint16_t kTvbgExt1043[] = {9059,4406,632,497,632,497,632,497,632,497,632,497,632,497,632,1604,632,497,632,1604,632,1604,632,1604,632,1604,632,1604,632,1604,632,497,632,1604,632,497,632,1604,632,497,632,497,632,1604,632,497,632,497,632,497,632,1604,632,497,632,1604,632,1604,632,497,632,1604,632,1604,632,1604,637};
static const uint16_t kTvbgExt1044[] = {4650,4371,618,1634,618,512,618,1634,618,512,618,512,618,512,618,512,618,512,618,1634,618,512,618,1634,618,512,618,512,618,512,618,512,618,512,618,512,618,1634,618,512,618,512,618,512,618,512,618,512,618,512,618,1634,618,512,618,1634,618,1634,618,1634,618,1634,618,1634,618,1634,602};
static const uint16_t kTvbgExt1045[] = {9094,4432,580,549,580,549,580,1679,580,549,580,549,580,549,580,1679,580,549,580,1679,580,1679,580,549,580,1679,580,1679,580,1679,580,549,580,1679,580,549,580,1679,580,549,580,549,580,1679,580,549,580,549,580,549,580,1679,580,549,580,1679,580,1679,580,549,580,1679,580,1679,580,1679,580};
static const uint16_t kTvbgExt1046[] = {9200,4000,800,400,800,400,800,1600,800,400,800,400,800,400,800,1600,800,400,800,1600,800,1600,800,400,800,1600,800,1600,800,1600,800,400,800,1600,800,400,800,1600,800,400,800,400,800,1600,800,400,800,400,800,400,800,1600,800,400,800,1600,800,1600,800,400,800,1600,800,1600,800,1600,800};
static const uint16_t kTvbgExt1047[] = {1024,3072,1024,3072,1024,3072,1024,3072,1024,3072,1024,3072,1024,3072,1024,3072,1024,3072,1024,3072,1024,3072,1024,3072,1024,3072,1024,3072,1024,3072,1024,3072,1024,2048,1024,2048,1024,3072,1024,2048,1024,2048,1024,2048,1024,3072,1024,2048,1024,3072,1024,3072,1024,2048,1024,3072,1024,3072,1024,3072,1024,2048,1024,3072,1024,2048,1024,3072,1024,2048,1024,2048,1024,3072,1024,2048,1024,2048,1024,2048,1024,3072,1024,2048,1024,3072,1024,3072,1024,2048,1024,3072,1024,3072,1024,3072,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024,2048,1024};
static const uint16_t kTvbgExt1048[] = {8841,4299,578,474,578,474,578,1547,578,474,578,474,578,474,578,1547,578,474,578,1547,578,1547,578,474,578,1547,578,1547,578,1547,578,474,578,1547,578,474,578,1547,578,474,578,474,578,1547,578,474,578,474,578,474,578,1547,578,474,578,1547,578,1547,578,474,578,1547,578,1547,578,1547,582};
static const uint16_t kTvbgExt1049[] = {9123,4373,640,465,640,465,640,1608,640,465,640,465,640,465,640,1608,640,465,640,1608,640,1608,640,465,640,1608,640,1608,640,1608,640,465,640,1608,640,465,640,1608,640,465,640,465,640,1608,640,465,640,465,640,465,640,1608,640,465,640,1608,640,1608,640,465,640,1608,640,1608,640,1608,614};
static const uint16_t kTvbgExt1050[] = {9054,4422,633,487,633,1609,633,487,633,487,633,487,633,487,633,487,633,487,633,1609,633,487,633,1609,633,1609,633,1609,633,1609,633,487,633,1609,633,1609,633,487,633,1609,633,487,633,487,633,487,633,1609,633,487,633,487,633,1609,633,487,633,1609,633,1609,633,1609,633,487,633,1609,634};
static const uint16_t kTvbgExt1051[] = {9096,4435,629,480,629,1603,629,480,629,480,629,480,629,480,629,480,629,480,629,480,629,1603,629,480,629,480,629,480,629,480,629,480,629,480,629,480,629,1603,629,480,629,1603,629,480,629,480,629,480,629,480,629,1603,629,480,629,1603,629,480,629,1603,629,1603,629,1603,629,1603,622};
static const uint16_t kTvbgExt1052[] = {582,1370,582,397,582,1370,582,397,582,1370,582,397,582,397,582,397,582,397,582,397,582};
static const uint16_t kTvbgExt1053[] = {9038,4366,603,483,603,1602,603,483,603,1602,603,1602,603,1602,603,483,603,1602,603,1602,603,1602,603,483,603,1602,603,483,603,1602,603,483,603,1602,603,483,603,483,603,483,603,483,603,483,603,483,603,483,603,483,603,1602,603,1602,603,1602,603,1602,603,1602,603,1602,603,1602,603,1602,603};
static const uint16_t kTvbgExt1054[] = {3680,3650,871,873,871,873,871,873,871,873,871,873,871,873,871,873,871,873,871,873,871,873,871,2815,871,2815,871,2815,871,2815,871,2815,871,2815,871,2815,871,2815,871,2815,871,2815,871,2815,871,873,871};
static const uint16_t kTvbgExt1055[] = {3710,3616,929,834,929,834,929,834,929,834,929,834,929,834,929,834,929,834,929,834,929,834,929,2764,929,2764,929,2764,929,2764,929,2764,929,2764,929,2764,929,2764,929,2764,929,2764,929,2764,929,834,927};
static const uint16_t kTvbgExt1056[] = {9023,4442,578,524,578,524,578,524,578,524,578,524,578,1642,578,524,578,524,578,1642,578,1642,578,1642,578,1642,578,1642,578,1642,578,1642,578,1642,578,1642,578,1642,578,1642,578,1642,578,524,578,524,578,524,578,524,578,524,578,524,578,524,578,524,578,1642,578,1642,578,1642,578,1642,576};
static const uint16_t kTvbgExt1057[] = {3402,3318,861,787,861,2476,861,787,861,2476,861,787,861,787,861,787,861,2476,861,787,861,2476,861,787,861,787,861,2476,861,787,861,2476,861,787,861,2476,861,2476,861,2476,861,787,861,2476,861,787,861,2476,861,2476,846};
static const uint16_t kTvbgExt1058[] = {8887,4273,624,434,624,434,624,1530,624,434,624,434,624,434,624,434,624,1530,624,1530,624,434,624,434,624,1530,624,1530,624,1530,624,1530,624,434,624,434,624,1530,624,434,624,434,624,1530,624,434,624,434,624,434,624,1530,624,434,624,1530,624,1530,624,434,624,1530,624,1530,624,1530,623};
static const uint16_t kTvbgExt1059[] = {8994,4433,592,569,592,569,592,1654,592,569,592,569,592,569,592,569,592,1654,592,1654,592,569,592,569,592,1654,592,1654,592,1654,592,1654,592,569,592,569,592,1654,592,569,592,569,592,1654,592,569,592,569,592,569,592,1654,592,569,592,1654,592,1654,592,569,592,1654,592,1654,592,1654,599};
static const uint16_t kTvbgExt1060[] = {9088,4483,640,633,640,633,640,1669,640,633,640,633,640,633,640,633,640,1669,640,1669,640,633,640,633,640,1669,640,1669,640,1669,640,1669,640,633,640,633,640,1669,640,633,640,633,640,1669,640,633,640,633,640,633,640,1669,640,633,640,1669,640,1669,640,633,640,1669,640,1669,640,1669,640};
static const uint16_t kTvbgExt1061[] = {9080,4407,634,1596,634,479,634,1596,634,1596,634,1596,634,1596,634,1596,634,479,634,479,634,1596,634,479,634,479,634,479,634,479,634,479,634,1596,634,1596,634,1596,634,1596,634,1596,634,479,634,479,634,479,634,1596,634,479,634,479,634,479,634,479,634,1596,634,1596,634,1596,634,479,634};
static const uint16_t kTvbgExt1062[] = {9035,4399,631,487,631,1604,631,487,631,1604,631,1604,631,1604,631,1604,631,487,631,1604,631,487,631,1604,631,487,631,487,631,487,631,487,631,1604,631,1604,631,1604,631,1604,631,1604,631,1604,631,487,631,487,631,487,631,487,631,487,631,487,631,487,631,487,631,1604,631,1604,631,1604,631};
static const uint16_t kTvbgExt1063[] = {9036,4449,615,508,615,1635,615,1635,615,1635,615,1635,615,1635,615,1635,615,508,615,1635,615,508,615,508,615,508,615,508,615,508,615,508,615,1635,615,508,615,1635,615,508,615,1635,615,508,615,1635,615,508,615,508,615,1635,615,508,615,1635,615,508,615,1635,615,508,615,1635,615,1635,616};
static const uint16_t kTvbgExt1064[] = {8853,4532,533,589,533,1714,533,589,533,1714,533,1714,533,1714,533,1714,533,589,533,1714,533,589,533,1714,533,589,533,589,533,589,533,589,533,1714,533,1714,533,589,533,1714,533,1714,533,1714,533,589,533,589,533,589,533,589,533,1714,533,589,533,589,533,589,533,1714,533,1714,533,1714,533};
static const uint16_t kTvbgExt1065[] = {9067,4393,642,470,642,1600,642,470,642,1600,642,1600,642,1600,642,1600,642,470,642,1600,642,470,642,1600,642,470,642,470,642,470,642,470,642,1600,642,1600,642,470,642,1600,642,1600,642,1600,642,470,642,470,642,470,642,470,642,1600,642,470,642,470,642,470,642,1600,642,1600,642,1600,642};
static const uint16_t kTvbgExt1066[] = {8800,4400,550,1650,550,550,550,1650,550,1650,550,1650,550,1650,550,1650,550,550,550,550,550,1650,550,550,550,550,550,550,550,550,550,550,550,1650,550,1650,550,1650,550,1650,550,1650,550,550,550,550,550,550,550,1650,550,550,550,550,550,550,550,550,550,1650,550,1650,550,1650,550,550,550};
static const uint16_t kTvbgExt1067[] = {9063,4448,582,1672,582,1672,582,550,582,550,582,1672,582,1672,582,1672,582,550,582,550,582,1672,582,550,582,1672,582,1672,582,550,582,550,582,1672,582,1672,582,550,582,550,582,550,582,550,582,550,582,1672,582,550,582,550,582,1672,582,1672,582,1672,582,1672,582,1672,582,550,582,1672,573};
static const uint16_t kTvbgExt1068[] = {736,253,736,4444,736,4444,736,253,736,4444,736,253,736,4444,736,4444,736,253,736,4444,736,4444,736,253,736,4444,736,4444,736,4444,736,253,736};
static const uint16_t kTvbgExt1069[] = {692,4908,692,4908,692,304,692,4908,692,304,692,4908,692,4908,692,304,692,4908,692,4908,692,304,692,4908,692,4908,692,4908,692,304,692,4908,692,4908,692,304,692,4908,692,4908,692,304,631};
static const uint16_t kTvbgExt1070[] = {2374,569,1207,588,573,588,1207,588,573,588,1207,588,573,588,573,588,573,588,1207,588,573,588,573,588,567};
static const uint16_t kTvbgExt1071[] = {2478,503,1278,501,666,501,1278,501,666,501,1278,501,666,501,666,501,666,501,1278,501,666,501,1278,501,1278,501,666,501,1278,501,666,501,1278,501,1278,501,666,501,666,501,1278,501};
static const uint16_t kTvbgExt1072[] = {2791,920,460,920,460,460,460,460,1412,1379,460,460,493,460,427,460,460,493,460,427,460,493,460,493,427,460,493,460,460,427,493,460,952,427,460,920,493,427,460};
static const uint16_t kTvbgExt1073[] = {2791,952,493,887,460,460,493,427,460,952,920,460,460,493,460,427,493,460,460,427,493,460,493,460,460,427,493,460,460,427,493,460,493,427,920,460,493,887,493,460,460};
static const uint16_t kTvbgExt1074[] = {2791,952,460,952,460,493,427,493,1412,1412,460,493,460,493,427,493,460,493,460,493,460,493,460,493,427,525,460,460,460,493,460,493,952,493,460,952,460,460,460,65535,2791,985,427,952,460,493,460,493,1379,1412,460,493,460,493,460,493,460,493,460,493,460,460,460,493,460,493,427,525,460,493,460,493,952,460,460,952,460,493,427,65535,2791,952,460,952,460,493,460,493,1379,1412,460,493,427,525,427,525,427,493,460,493,460,493,427,525,460,493,460,493,460,460,460,493,952,493,460,952,427,525,460,65535,2824,952,460,920,460,493,460,493,1412,1412,460,460,460,493,460,493,460,493,460,493,460,493,427,525,427,493,460,493,427,525,460,493,952,493,460,920,427,525,427,65535,2759,985,460,952,460,493,427,493,1379,1445,460,493,460,493,427,525,460,493,427,493,460,493,460,493,460,493,460,493,460,493,460,460,952,493,460,952,427,525,460,65535,2791,985,460,920,493,427,460,493,1412,1445,460,493,460,460,460,493,460,493,460,493,460,493,460,460,460,525,427,493,460,493,460,493,952,493,460,920,427,493,460,65535,2791,920,460,952,460,493,460,493,1412,1379,460,493,460,493,460,493,460,493,460,493,427,493,460,493,427,525,460,493,460,493,460,493,920,493,460,952,460,493,460,65535,2759,985,460,920,460,493,460,460,1412,1445,460,493,460,493,427,460,493,460,460,493,460,493,460,493,460,493,493,460,460,460,493,460,952,525,460,920,460,493,427};
static const uint16_t kTvbgExt1075[] = {2529,690,1248,690,624,657,1248,690,624,657,1281,657,624,657,624,690,1248,690,591,690,624,657,624,657,624,27815,2529,690,1248,690,591,690,1248,690,591,690,1248,690,624,657,624,657,1281,657,624,690,591,690,624,657,624,27815,2529,690,1248,690,624,657,1248,690,624,657,1281,657,624,657,624,690,1248,690,591,690,624,657,624,657,624,27815,2529,690,1248,690,624,657,1248,690,624,657,1281,657,624,657,624,690,1248,690,591,690,591,690,624,657,624,27815,2529,690,1248,690,591,690,1248,690,624,657,1281,657,624,657,624,690,1248,657,624,690,591,690,624,657,624,27815,2529,690,1248,690,591,690,1248,690,624,657,1248,690,624,657,624,690,1248,657,624,690,591,690,624,657,624,27815,2529,690,1248,690,591,690,1248,690,624,657,1248,690,624,657,624,690,1248,657,624,690,591,690,624,657,624,27815,2529,690,1248,690,591,690,1248,690,624,657,1248,690,624,657,624,657,1281,657,624,690,591,690,624,657,624};
static const uint16_t kTvbgExt1076[] = {9753,4893,591,624,558,657,558,1839,591,624,591,624,591,624,591,624,558,657,591,1839,558,1872,558,657,558,1872,558,1872,558,1872,558,1872,591,1806,624,591,624,591,591,624,624,1806,591,624,591,624,591,624,558,657,591,1839,558,1872,558,1872,558,657,591,1839,591,1839,591,1839,558,1839,591,43513,9753,2463,558,65535,9688,2496,591,65535,9753,2463,591,65535,9721,2496,591};
static const uint16_t kTvbgExt1077[] = {4762,4762,657,558,657,525,657,1773,624,1773,657,558,657,1773,624,558,657,558,657,525,657,558,657,1773,657,1741,657,558,624,1773,657,558,657,525,657,591,624,1773,657,1741,657,1773,657,1741,657,558,624,591,657,525,657,1741,657,591,624,558,657,558,657,525,657,1773,657,1741,657,1773,624,50409,4893,4762,657,1773,657,65535,4893,4762,657,1773,657,65535,4860,4729,657,1741,657,65535,4827,4762,657,1741,657,65535,4893,4762,657,1741,657,65535,4860,4795,624,1773,657,65535,4860,4762,657,1773,657,65535,4893,4762,657,1773,624,65535,4893,4762,657,1741,657,65535,4893,4762,657,1741,657,65535,4860,4795,624,1773,657,65535,4827,4762,657,1773,657};
static const uint16_t kTvbgExt1078[] = {9753,4860,558,657,558,624,591,1839,591,624,558,657,558,624,591,624,591,624,591,1839,558,1839,591,624,591,1839,558,1839,591,1839,558,1839,591,1839,558,657,558,624,591,624,591,1839,591,624,558,657,558,624,591,624,591,1839,558,1839,591,1839,558,657,558,1839,591,1839,558,1839,591,1839,558,43513,9721,2463,558};
static const uint16_t kTvbgExt1079[] = {9458,4762,591,624,525,657,558,1839,657,558,525,657,558,624,558,624,558,657,558,1839,591,1839,558,624,558,1839,558,1872,558,1839,591,1839,624,1773,591,624,525,657,558,624,558,1872,558,624,558,624,558,624,558,657,558,1839,657,1773,558,1839,591,591,558,1872,624,1773,657,1773,624,1773,558,43743,9655,2430,624,65535,9622,2430,558,65535,9589,2364,558,65535,9622,2430,591,65535,9688,2364,558,65535,9622,2430,525,65535,9589,2430,591,65535,9622,2430,591};
static const uint16_t kTvbgExt1080[] = {4795,4893,558,1872,558,1872,525,1905,558,657,558,657,558,657,558,657,558,657,558,1872,558,1872,525,1905,525,690,525,690,525,690,558,657,525,690,525,1905,558,657,558,657,558,1872,558,1872,525,690,558,657,525,1905,525,690,525,1905,558,1872,525,690,525,690,525,1905,525,1905,558,657,558};
static const uint16_t kTvbgExt1081[] = {4827,4893,525,1905,525,1905,525,1905,493,722,493,722,525,690,525,690,525,690,525,1905,558,1872,558,1872,558,657,558,657,558,657,558,657,525,690,525,690,558,657,558,657,558,1872,558,1872,525,690,525,690,558,1872,558,1872,558,1872,558,1872,558,690,525,690,525,1905,493,1938,493,722,525};
static const uint16_t kTvbgExt1082[] = {4827,4926,525,1872,624,1773,624,1741,657,558,624,558,624,558,525,657,525,657,558,1806,657,1741,657,1773,624,558,525,624,591,624,525,657,624,591,591,525,657,1741,657,525,657,558,525,657,525,657,558,624,624,591,591,1741,657,558,624,1741,558,1839,558,1872,525,1872,591,1773,657,1773,624,50442,4926,4795,657,1741,657,1741,558,1839,657,591,591,558,624,558,624,558,525,657,525,1872,525,1872,591,1839,591,525,657,558,624,558,624,558,525,657,525,657,525,1905,591,591,591,558,624,558,624,558,525,657,525,657,525,1872,558,624,624,1741,657,1741,657,1741,657,1741,558,1839,558,1872,525};
static const uint16_t kTvbgExt1083[] = {4762,4893,558,1872,558,1872,558,1839,591,624,591,624,624,624,558,657,558,657,558,1839,591,1839,558,1872,558,657,591,624,558,657,591,624,591,624,558,1872,558,657,591,624,591,1839,591,1806,591,624,591,624,591,1839,558,657,558,1872,558,1872,591,624,558,657,558,1839,591,1839,558,657,591};
static const uint16_t kTvbgExt1084[] = {4762,4893,591,1839,558,1872,558,1839,591,624,591,624,591,624,624,624,591,624,591,1806,591,1839,591,1839,558,657,558,657,558,657,591,624,558,657,591,624,591,624,591,624,591,1839,591,1806,591,657,558,657,558,1839,591,1839,591,1839,558,1872,558,657,591,624,558,1839,591,1839,558,657,624};
static const uint16_t kTvbgExt1085[] = {4795,4795,657,1773,657,1773,657,1773,657,558,657,558,657,558,657,558,657,558,657,1773,657,1773,657,1773,657,558,657,558,657,558,657,558,657,558,657,558,657,1773,657,1773,657,558,657,558,657,1773,657,1773,657,1773,657,1773,657,558,657,558,657,1773,657,1773,657,558,657,558,657,558,657,49457,4860,4795,657,1773,657,1773,657,1773,657,558,657,558,657,558,657,558,657,558,657,1773,657,1773,657,1773,657,558,657,558,657,558,657,558,657,558,657,558,657,1773,657,1773,657,558,657,558,657,1773,657,1773,657,1773,657,1773,657,558,657,558,657,1773,657,1773,657,558,657,558,657,558,657,49457,4860,4795,657,1773,657,1773,657,1773,657,558,657,558,657,558,657,558,657,558,657,1773,657,1773,657,1773,657,558,657,558,657,558,657,558,657,558,657,558,657,1773,657,1773,657,558,657,558,657,1773,657,1741,690,1741,690,1741,690,558,657,558,657,1741,690,1741,690,525,690,525,690,525,690};
static const uint16_t kTvbgExt1086[] = {4762,4827,657,1773,657,1773,657,1773,657,558,657,558,624,591,657,558,657,558,624,1806,624,1806,657,1773,624,591,624,591,657,558,657,558,657,558,657,558,657,1773,657,1773,657,558,624,591,657,1773,657,1773,657,1773,657,1773,657,558,657,558,624,1806,657,1773,657,558,657,558,657,558,657};
static const uint16_t kTvbgExt1087[] = {558,27027,4696,4729,591,1773,591,1773,591,1806,558,624,591,591,591,591,591,624,558,591,591,1773,657,1741,591,1773,591,591,591,591,591,591,591,591,591,624,558,624,558,1806,558,1806,558,624,558,657,558,1806,591,1773,591,1773,591,1773,591,624,525,624,591,1773,591,1773,591,624,591,591,558,624,591,16223,920,31198,4696,4762,591,1773,558,1806,591,1773,591,624,525,624,591,624,558,591,558,657,525,1839,591,1773,558,1806,558,624,558,624,591,624,525,657,558,624,558,624,558,1806,591,1773,591,591,591,591,591,1773,591,1806,525,1839,558,1839,525,624,558,657,558,1806,591,1773,591,558,591,624,591,624,525,48373,4696,4729,558,1806,591,1806,558,1806,558,624,591,624,525,624,558,657,591,558,591,1773,591,1806,591,1806,558,591,591,624,558,591,591,624,558,591,591,624,591,1773,591,1773,591,591,591,591,591,1806,591,1773,591,1773,591,1773,591,591,591,591,558,1839,558,1806,558,624,591,624,525,624,558,7159,131,41149,4663,4729,591,1806,591,1773,591,1773,558,657,558,591,591,624,591,558,591,624,591,1773,591,1773,591,1773,591,624,558,591,591,624,591,558,591,624,558,591,591,1806,591,1806,558,591,591,624,558,1806,558,1806,591,1773,591,1773,624,591,558,624,558,1806,591,1773,591,591,558,624,591,591,591};
static const uint16_t kTvbgExt1088[] = {4663,4762,591,1773,591,1806,558,1806,558,624,591,591,558,624,591,591,591,591,591,1773,657,1708,591,1806,558,624,591,591,558,624,591,624,558,591,591,624,558,1806,591,1773,558,624,591,591,591,1773,591,1773,591,1806,591,1773,591,591,591,591,591,1773,591,1773,591,624,591,591,558,624,591,48308,4729,4762,558,1806,558,1806,591,1773,591,591,591,558,624,591,591,591,591,624,558,1806,558,1806,558,1806,591,591,591,591,591,591,591,591,591,591,591,624,591,1773,591,1773,591,591,558,624,591,1773,591,1773,591,1773,591,1806,591,591,591,624,558,1806,558,1806,525,558,690,591,591,591,591,48340,4696,4729,591,1806,591,1773,591,1773,591,591,558,624,591,624,558,591,558,657,591,1773,591,1773,591,1773,591,591,591,591,591,624,558,591,624,591,558,591,591,1806,591,1773,558,624,591,591,591,1773,591,1806,558,1806,558,1806,558,624,591,624,525,1839,624,296,131,1346,591,558,591,624,591,591,558,48406,4663,4729,591,1806,558,1806,591,1773,591,591,591,591,591,624,558,591,591,624,591,1773,591,1773,591,1773,591,624,558,591,591,624,525,624,591,624,591,558,591,1806,591,1806,525,624,591,624,558,1806,558,1806,591,1773,591,1773,591,591,591,624,558,1806,591,1773,591,591,558,624,591,591,558};
static const uint16_t kTvbgExt1089[] = {9655,4729,657,525,624,1741,591,1741,624,558,624,525,624,525,591,525,624,1773,624,1741,591,525,624,1773,624,525,591,525,624,558,624,525,525,591,624,1741,657,525,624,525,591,558,624,558,624,1741,591,1741,624,558,624,525,591,1741,624,1773,624,1741,591,1741,624,558,624,525,591,1741,624,46797,9622,2364,624};
static const uint16_t kTvbgExt1090[] = {9721,4893,558,690,525,1872,591,1872,558,624,591,657,558,690,525,624,624,1839,591,1872,525,722,558,1839,591,624,591,657,591,624,558,657,624,657,525,1806,690,1806,558,1839,591,1905,591,591,591,624,591,657,558,657,558,657,558,657,591,657,558,657,558,1839,591,1872,558,1872,558,1905,460};
static const uint16_t kTvbgExt1091[] = {9721,4860,558,657,558,657,558,657,558,624,558,657,558,657,591,1839,558,657,558,1872,591,1839,558,1839,591,1839,558,1872,591,1839,558,657,558,1872,558,657,591,1839,558,657,525,657,558,1872,558,657,558,657,558,657,558,1872,558,657,591,1806,591,1839,591,624,558,1872,558,1872,558,1872,558,43152,9655,2496,558};
static const uint16_t kTvbgExt1092[] = {9688,4827,657,558,657,1773,624,1773,657,1773,657,1773,690,1741,690,1741,722,460,657,1806,657,525,657,591,624,525,657,558,722,493,624,591,624,1839,591,591,657,1741,657,1773,624,1806,624,1806,657,1773,657,1806,591,558,657,1773,657,558,657,558,624,558,657,591,657,558,591,624,591,1839,591,42922,9753,2332,690};
static const uint16_t kTvbgExt1093[] = {9721,4795,624,558,657,1773,657,1839,591,1806,624,1806,624,1773,657,1773,657,558,624,1806,657,525,722,525,591,591,690,493,690,525,624,591,624,1806,624,1806,624,1773,657,1839,591,1806,624,1773,657,1773,690,1741,690,525,657,525,657,558,657,558,624,624,591,624,624,558,591,591,624,1806,657,42922,9721,2364,657,65535,9721,2397,624};
static const uint16_t kTvbgExt1094[] = {9721,4860,591,591,591,1806,591,591,591,1806,591,1806,591,1806,591,1806,591,591,591,1806,591,591,591,1806,591,591,591,591,591,591,591,591,591,1806,591,1806,591,1806,591,1806,591,1806,591,1806,591,591,591,591,591,591,591,591,591,591,591,591,591,591,591,591,591,1806,591,1806,591,1806,591};
static const uint16_t kTvbgExt1095[] = {9721,4795,591,591,624,1806,591,1806,624,1773,624,1806,624,1773,624,1806,624,591,558,1839,591,591,624,591,624,591,591,591,657,558,657,558,591,1806,657,558,657,1741,624,591,624,1806,558,624,624,1773,624,591,624,591,591,591,624,591,624,1773,624,591,657,1741,624,591,624,1773,657,1773,624,44630,9721,2364,657,65535,9688,2397,657};
static const uint16_t kTvbgExt1096[] = {9688,4893,657,558,591,624,591,657,558,1839,591,1839,591,1806,591,1839,591,624,591,1839,558,1839,591,1839,591,624,591,624,591,624,591,657,558,1839,591,624,591,657,558,1839,591,1839,591,624,591,624,591,1839,591,1806,591,1839,591,1839,558,657,591,624,591,1839,558,1839,591,624,591,657,558,43283,9688,2430,591};
static const uint16_t kTvbgExt1097[] = {9688,4893,591,624,624,591,591,657,558,1839,591,1839,558,1839,624,1806,591,624,591,1839,558,1839,591,1839,591,624,591,624,591,657,558,657,591,1806,591,657,558,657,591,1806,591,1839,591,624,591,624,558,1872,591,1806,591,1839,591,1839,558,657,591,624,591,1839,558,1839,591,657,558,657,591,43250,9655,2496,591};
static const uint16_t kTvbgExt1098[] = {9589,4729,657,558,690,1708,690,525,690,493,657,558,657,558,690,493,690,525,657,558,657,558,657,525,690,525,657,558,657,1741,657,558,657,1741,657,558,657,525,690,525,657,558,657,558,657,525,690,525,657,1741,690,1708,690,1741,657,1741,657,1741,657,1741,657,1741,657,1741,690,525,657,49227,9721,2364,657,65535,9786,2266,722};
static const uint16_t kTvbgExt1099[] = {9786,4795,657,525,690,525,690,525,558,1839,690,525,690,525,690,525,690,525,591,1806,690,1741,657,1741,657,525,690,1741,591,1806,591,1806,624,1806,591,624,657,558,558,624,690,525,690,1741,591,624,525,657,690,525,690,1708,624,1806,591,1806,624,1806,591,624,558,1839,657,1741,657,1773,657,43382,9688,2397,624,65535,9688,2430,591};
static const uint16_t kTvbgExt1100[] = {9556,4926,558,624,591,624,558,690,525,1872,558,657,558,657,558,657,558,657,558,1872,525,1872,591,1872,558,624,591,1872,525,1872,558,1872,558,1872,558,657,558,657,525,690,558,624,591,1872,525,657,591,624,558,690,525,1872,558,1872,558,1872,558,1872,525,690,558,1872,525,1872,591,1872,558,43119,9622,2463,558};
static const uint16_t kTvbgExt1101[] = {4236,4368,460,2233,427,2233,525,2167,493,2200,460,1149,493,1117,493,2200,493,2200,493,1117,493,1149,460,1182,460,2200,460,1149,493,1117,493,1149,493,1117,460,2200,493,2200,493,1149,460,1149,525,2167,460,2200,460,2233,525,1084,493,9195,4236,4368,525,2135,525,2167,493,2200,460,2233,460,1149,427,1182,493,2200,493,2200,460,1149,460,1149,493,1182,427,2200,427,1215,460,1149,493,1117,493,1149,460,2200,493,2200,493,1117,493,1149,493,2167,493,2200,460,2233,493,1117,493,9162,4236,4368,493,2200,493,2200,460,2233,427,2233,493,1149,460,1182,460,2233,460,2200,493,1117,460,1149,493,1117,493,2233,460,1117,427,1215,427,1182,460,1149,493,2200,493,2200,460,1149,493,1117,493,2200,493,2200,493,2200,427,1182,427};
static const uint16_t kTvbgExt1102[] = {3941,3941,493,1970,493,1970,493,1970,493,1970,493,1970,493,985,493,1970,493,1970,493,1970,493,985,493,985,493,985,493,985,493,985,493,985,493,985,493,985,493,1970,493,985,493,985,493,985,493,1970,493,1970,493,1970,493};
static const uint16_t kTvbgExt1103[] = {427,296,164,296,164,657,164,296,164,821,164,657,164,296,164,296,164,296,164,296,164,657,164,493,164,657,164,296,164,296,164,821,164,296,164,65535,427,296,164,296,164,657,164,296,164,821,164,657,164,296,164,296,164,296,164,296,164,657,164,493,164,657,164,296,164,296,164,821,164,296,164};
static const uint16_t kTvbgExt1104[] = {9688,4762,591,657,624,591,624,591,591,624,591,657,591,624,591,624,624,591,591,1839,591,1839,624,1806,624,591,591,1839,591,1839,591,1839,591,1839,624,591,591,624,591,1839,591,1839,591,624,591,624,591,657,624,591,624,1806,624,1773,624,624,624,591,591,1839,624,1806,591,1839,591,1839,624,44137,9688,2430,624,65535,9655,2430,624,65535,9655,2430,591,65535,9655,2430,624};
static const uint16_t kTvbgExt1105[] = {9688,4795,624,591,624,591,624,591,624,624,624,591,591,624,591,624,624,624,591,1806,624,1806,591,1839,591,624,624,1806,624,1806,591,1839,624,1806,591,624,591,624,591,1839,591,1839,591,624,624,624,591,624,624,591,624,1806,591,1839,624,591,624,591,591,1839,624,1806,591,1839,624,1806,591,44203,9655,2430,624,65535,9655,2430,591,65535,9655,2430,591,65535,9655,2430,591};
static const uint16_t kTvbgExt1106[] = {985,920,1938,920,985,952,985,920,985,920,985,1872,1970,920,985,1872,985,920,1970,920,985,65535,985,952,1938,920,985,952,985,920,985,920,985,1872,1938,952,985,1839,1018,920,1938,952,985,65535,985,952,1938,920,985,952,985,920,985,920,985,1872,1938,952,985,1872,985,920,1938,952,985,65535,985,920,1970,920,985,920,985,952,985,920,985,1872,1938,920,985,1872,985,952,1938,920,985,65535,985,920,1938,952,985,920,985,920,985,920,1018,1839,1970,920,985,1872,985,920,1970,920,985,65535,985,952,1938,920,985,920,1018,920,985,920,985,1872,1938,920,985,1872,985,952,1938,920,985};
static const uint16_t kTvbgExt1107[] = {4204,4269,591,2135,591,2102,624,2102,591,2135,591,1018,624,1018,591,2102,624,1018,591,2135,591,1018,624,2102,591,1018,624,1018,591,1051,591,1018,624,1018,591,2102,624,2102,591,1051,591,2102,624,1018,591,2135,591,1018,591,2135,591,9753,4401,4269,591,2135,591,2102,624,2102,591,2135,591,1018,624,1018,591,2102,624,1018,591,2135,591,1018,624,2102,591,1051,591,1018,591,1051,591,1018,624,1018,591,2135,591,2102,624,1018,591,2102,624,1018,591,2135,591,1018,624,2102,591,9786,4368,4302,624,2069,624,2102,591,2102,624,2102,591,1051,591,1018,624,2102,591,1051,591,2102,624,1018,591,2135,591,1018,591,1051,591,1018,624,1018,591,1051,591,2102,624,2102,591,1018,624,2102,591,1051,591,2102,624,1018,591,2135,591};
static const uint16_t kTvbgExt1108[] = {4236,4269,591,2135,591,2135,591,2102,591,2135,591,1018,591,1051,591,2135,525,1084,591,2135,591,1018,591,2135,591,1051,591,1018,591,1051,591,1018,558,1084,591,2135,525,2167,558,1084,525,2200,525,1084,558,2167,525,1084,558,2167,558,9819,4302,4335,558,2167,558,2167,525,2200,525,2167,558,1084,525,1084,558,2167,558,1084,525,2167,558,1084,525,2200,525,1084,558,1084,525,1084,558,1084,525,1117,525,2167,558,2167,525,1117,525,2167,558,1084,525,2167,558,1084,558,2167,591,9753,4335,4335,558,2167,525,2200,525,2167,558,2167,525,1117,525,1084,558,2167,525,1084,558,2167,558,1084,525,2167,558,1084,558,1084,525,1084,558,1084,525,1084,558,2167,558,2167,525,1084,558,2167,558,1084,525,2167,558,1084,558,2167,525};
static const uint16_t kTvbgExt1109[] = {9786,4827,657,558,690,525,690,558,657,558,690,525,690,525,690,558,657,1773,690,1741,657,1773,657,1773,657,1806,624,1806,657,1773,690,1741,690,525,690,525,690,1773,624,591,690,525,690,1741,657,591,657,558,690,525,690,1741,657,558,690,1773,624,1806,657,558,690,1741,657,1773,657,1773,657,43020,9786,4827,657,591,690,525,690,525,690,525,690,558,657,558,690,525,690,1741,657,1773,657,1806,624,1806,657,1773,657,1773,657,1773,657,1773,657,591,657,558,690,1741,657,558,690,525,690,1773,624,591,690,525,690,525,690,1675,722,591,690,1741,690,1741,690,525,690,1741,657,1806,624,1773,690};
static const uint16_t kTvbgExt1110[] = {2824,985,394,558,394,558,394,1018,427,1018,952,493,394,525,427,558,394,525,427,525,427,558,394,558,394,525,952,952,427,525,427,525,427,558,394,525,394,591,920,493,361,1084,920,952,394,558,394,558,394,558,394,558,952,493,361,1051,394,558,394};
static const uint16_t kTvbgExt1111[] = {9753,4827,624,1773,657,591,657,558,591,657,624,591,624,591,591,624,624,624,624,591,624,1806,624,591,624,591,591,1839,657,1806,624,1806,558,657,657,591,624,1806,624,1806,624,1806,624,1806,591,657,558,657,624,591,591,1839,657,591,624,591,624,591,624,591,624,1806,657,1806,558,1872,624,64892,9753,4827,624,1806,624,591,657,558,657,591,558,657,624,591,624,591,591,657,624,591,657,1773,624,591,624,591,690,1773,624,1806,624,1806,657,558,657,591,624,1806,624,1806,624,1806,657,1773,657,591,624,591,624,591,657,1773,657,591,657,558,624,591,624,591,657,1773,690,1773,657,1773,657};
static const uint16_t kTvbgExt1112[] = {9688,4827,591,591,591,1806,591,591,591,591,591,1806,591,1806,591,591,591,591,591,1806,591,591,591,1806,591,1806,591,591,591,591,591,1806,591,1806,591,591,591,1806,591,591,591,591,591,591,591,591,591,591,591,591,591,1806,591,591,591,1806,591,1806,591,1806,591,1806,591,1806,591,1806,591,43020,9688,4827,591};
static const uint16_t kTvbgExt1113[] = {1149,558,722,558,722,1478,722,1478,722,558,722,1478,722,558,722,1478,722,558,690,1511,722,1478,722,11133,1117,558,722,558,722,1478,722,1478,722,558,722,1478,722,558,690,1511,722,558,690,1511,690,1511,722};
static const uint16_t kTvbgExt1114[] = {9261,4532,624,591,591,1675,624,1675,624,591,591,558,591,1675,624,591,591,1675,624,1675,624,591,591,558,591,1675,624,1675,624,591,591,1675,624,558,591,591,591,558,591,1675,624,1675,624,1708,624,558,591,558,591,591,591,1675,624,1675,624,591,591,558,591,558,591,1675,624,1708,624,1675,624,27750,9228,4565,624,558,591,1675,624,1708,591,591,591,558,591,1708,591,591,591,1675,591,1708,591,624,591,558,591,1675,591,1741,558,624,591,1675,591,624,558,591,558,591,591,1675,591,1741,558,1741,591,591,591,591,558,591,558,1741,558,1741,591,591,591,558,591,591,558,1708,624,1675,591,1708,591,26929,9228,4532,624,591,591,1675,624,1675,624,591,591,558,591,1675,624,591,591,1675,624,1675,624,591,558,591,591,1675,624,1675,624,591,591,1675,591,591,591,591,558,591,591,1675,591,1708,591,1741,558,624,558,591,558,624,558,1708,591,1708,591,624,558,591,558,591,558,1708,591,1741,558,1741,591,26896,9195,4598,591,591,591,1675,591,1741,558,624,591,558,591,1675,591,624,591,1675,591,1708,591,624,558,591,591,1675,591,1708,558,657,558,1708,624,558,558,624,525,624,558,1708,591,1741,558,1741,525,657,558,624,493,657,493,1773,591,1708,558,657,493,657,493,657,525,1741,558,1773,525,1773,558,26929,9162,4630,558,624,558,1708,558,1741,558,657,558,591,558,1708,558,657,525,1741,525,1773,591,624,525,624,558,1708,558,1741,558,657,525,1741,525,657,558,591,525,657,493,1773,558,1741,558,1741,558,657,493,657,525,624,525,1773,525,1773,525,657,525,657,525,624,525,1741,558,1741,558,1773,525,26929,9162,4630,558,657,493,1773,558,1741,558,657,493,657,493,1773,558,624,558,1741,525,1773,558,624,558,624,525,1741,525,1773,591,591,558,1708,591,624,558,591,558,624,525,1741,558,1741,624,1675,591,624,558,591,591,558,591,1675,591,1675,657,591,591,558,591,591,591,1675,624,1675,624,1675,624,26863,9228,4565,624,591,591,1675,624,1675,624,558,591,591,591,1675,624,558,591,1675,624,1708,624,558,591,558,591,1708,591,1708,624,558,591,1675,624,591,591,558,591,591,591,1675,624,1675,624,1675,624,591,591,558,591,558,591,1675,624,1708,624,558,591,558,591,591,591,1675,624,1675,624,1675,624};
static const uint16_t kTvbgExt1115[] = {9655,4795,722,493,690,1773,624,558,657,591,624,591,657,558,624,591,624,591,657,1741,657,591,690,1708,690,1741,624,1773,657,1741,690,525,657,1773,624,1806,657,1773,591,624,624,591,690,1708,624,591,624,1806,624,558,657,558,657,591,722,1675,690,1708,657,591,657,1741,657,558,690,1675,690,43973,9753,2364,657};
static const uint16_t kTvbgExt1116[] = {9458,4729,591,558,624,591,591,1741,624,591,591,591,624,558,624,591,591,1741,624,591,591,591,624,1741,591,591,591,1773,591,1741,591,1773,591,591,591,1773,591,1773,591,1741,591,1741,624,1773,591,1741,624,1708,624,1773,558,591,624,591,591,624,558,591,624,591,591,591,591,591,591,591,624,44104,9458,2332,624};
static const uint16_t kTvbgExt1117[] = {9425,4729,624,591,624,558,591,1773,558,624,591,591,624,591,558,591,624,1773,558,591,624,591,591,1741,624,591,591,1741,624,1741,591,1773,624,558,591,1773,558,1773,624,1741,591,1741,624,1773,591,1741,591,1741,624,1773,558,591,624,591,591,591,591,591,591,624,591,591,591,591,591,591,624,44071,9425,2397,591,65535,9458,2364,591};
static const uint16_t kTvbgExt1118[] = {755,985,1938,985,952,952,952,985,952,952,952,1938,1938,952,952,1905,985,952,1938,952,952,65535,920,985,1872,1018,952,952,952,985,952,985,952,1905,1938,952,952,1938,952,985,1905,985,952};
static const uint16_t kTvbgExt1119[] = {9983,4893,591,624,624,591,624,624,591,624,624,1839,591,624,624,624,591,624,624,1839,591,1839,624,1839,591,624,624,591,624,1839,624,1839,591,1839,624,1839,591,624,624,591,624,624,591,624,624,624,591,624,624,591,624,624,624,1839,591,1839,624,1839,591,1839,624,1839,591,1839,624,1839,624,43973,9983,2430,591};
static const uint16_t kTvbgExt1120[] = {10049,4860,591,624,624,624,591,624,624,624,591,1872,591,624,624,624,591,657,591,1872,591,1839,624,1839,624,624,591,624,624,1839,591,1872,591,1872,591,657,591,624,591,657,591,624,591,657,591,624,591,657,591,624,591,1872,591,1872,591,1872,591,1872,591,1872,591,1872,591,1839,624,1839,591,44203,9819,2463,591,65535,9786,2463,591};
static const uint16_t kTvbgExt1121[] = {9491,4663,657,558,657,525,657,558,657,558,624,525,657,558,657,558,624,558,657,1741,657,1675,657,1741,657,1708,657,1708,657,1741,657,1708,657,1708,657,558,657,558,657,1675,657,1741,657,1708,657,558,624,558,657,558,657,1708,657,1708,657,558,657,525,657,558,657,1708,624,1741,657,1708,657,41904,9556,2266,657};
static const uint16_t kTvbgExt1122[] = {9655,4827,591,591,591,1806,591,591,591,591,591,1806,591,591,591,1806,591,1806,591,1806,591,591,591,1806,591,1806,591,591,591,1806,591,1806,591,591,591,591,591,591,591,1806,591,591,591,591,591,591,591,591,591,591,591,1806,591,1806,591,591,591,1806,591,1806,591,1806,591,1806,591,1806,591,41510,9655,2397,591};
static const uint16_t kTvbgExt1123[] = {9655,4827,591,591,591,1806,591,591,591,591,591,1806,591,591,591,1806,591,1806,591,591,591,591,591,1806,591,1806,591,591,591,1806,591,1806,591,591,591,1806,591,1806,591,1806,591,591,591,591,591,591,591,1806,591,591,591,591,591,591,591,591,591,1806,591,1806,591,1806,591,591,591,1806,591,42725,9655,2397,591};
static const uint16_t kTvbgExt1124[] = {9228,4532,493,1708,558,1675,558,558,525,624,525,558,558,1675,558,558,558,1675,558,1675,558,1675,525,1708,558,558,558,1675,525,624,558,558,558,525,525,22036,558,1675,558,1675,558,558,525,624,493,591,558,1675,558,558,558,1675,558,1675,591,1642,558,1675,558,558,558,1675,558,591,558,558,558,591,558};
static const uint16_t kTvbgExt1125[] = {9655,4795,624,1773,624,1773,657,558,657,558,657,558,657,558,657,558,657,1741,657,1741,657,558,657,1741,657,558,657,1741,657,558,657,1741,657,558,657,558,657,558,657,558,657,558,657,1741,657,558,657,558,657,1773,624,1773,624,1773,624,1773,657,1741,657,558,657,1741,657,1741,657,558,657,43907,9688,4795,657,1741,657,1741,657,558,657,558,657,558,657,558,657,558,657,1741,657,1741,657,558,657,1741,657,558,657,1741,657,558,657,1773,624,591,624,591,624,591,624,591,624,591,624,1773,624,591,624,591,624,1773,657,1741,657,1741,657,1741,657,1741,657,558,657,1741,657,1741,657,558,657};
static const uint16_t kTvbgExt1126[] = {9655,4860,624,591,525,690,591,624,624,591,525,690,591,624,558,657,525,690,591,1839,525,1905,591,1839,591,1839,525,690,591,1839,525,1872,624,1839,591,1839,525,690,591,1839,525,690,591,1839,591,624,591,1839,525,690,591,591,624,1839,591,591,624,1839,591,591,624,1839,591,591,624,1839,591};
static const uint16_t kTvbgExt1127[] = {9655,4860,624,591,558,690,591,591,624,591,624,624,591,591,624,591,558,690,591,1806,624,1806,624,1806,591,1839,624,591,591,1839,624,1806,624,1806,591,1839,624,591,591,1839,525,690,591,1839,624,591,591,1839,624,591,591,624,624,1806,591,624,624,1806,591,624,624,1806,591,624,624,1806,591};
static const uint16_t kTvbgExt1128[] = {9589,4827,624,591,591,624,591,624,591,624,591,624,591,1773,624,591,624,1773,624,1773,624,1773,624,1773,624,1773,624,1773,624,591,591,1806,591,624,558,624,591,624,624,1773,624,1773,624,1773,624,591,591,624,591,624,591,1773,624,1773,624,591,624,591,624,591,624,1773,624,1773,624,1773,624,42593,9589,2430,624};
static const uint16_t kTvbgExt1129[] = {9688,4762,657,558,624,591,624,558,690,525,657,558,657,1741,657,558,657,1741,657,1741,657,1741,657,1708,690,1708,657,1741,690,525,657,1741,690,525,690,525,657,558,657,1741,624,1741,657,1741,690,525,690,525,690,525,690,1708,690,1708,690,525,657,558,657,525,690,1708,690,1708,690,1708,690,42528,9655,2364,657};
static const uint16_t kTvbgExt1130[] = {361,1872,361,788,328,788,328,821,328,788,328,821,296,1938,328,1938,296,821,328,1938,296,821,328,821,296,821,328,1938,296,821,328,49424,361,1872,361,788,328,788,328,821,328,788,328,1938,328,788,328,821,296,1938,328,821,296,1938,328,1938,296,1938,328,821,296,1938,328,47158,328,1905,361,788,328,788,328,821,296,821,328,821,296,1938,328,1938,296,821,328,1938,296,821,328,821,296,821,328,1938,296,821,328};
static const uint16_t kTvbgExt1131[] = {3514,1773,427,460,427,427,460,1314,427,460,427,1314,460,427,460,1314,460,427,460,427,460,1314,460,427,427,460,427,1314,460,1314,427,460,427,460,427,427,460,427,460,427,427,460,427,460,427,460,427,1314,460,427,427,1346,427,427,460,427,460,427,460,1346,427,427,460,1314,427,460,427,460,427,427,460,427,460,427,460,427,427,460,427,460,427,427,460,1314,427,460,427,460,427,427,460,1314,427,460,427,460,427,460,427,65535,3547,1773,427,460,427,427,460,1314,427,460,427,1314,460,427,460,1314,427,460,427,460,427,1314,460,427,427,460,427,1314,460,1314,460,427,460,427,460,427,460,427,460,427,427,460,427,460,427,460,427,1314,460,427,427,1346,427,427,460,427,460,427,427,1346,427,427,460,1314,460,427,427,460,427,460,427,427,493,394,493,394,460,460,427,460,427,427,460,1314,427,460,427,460,427,427,460,1314,460,427,427,460,427,460,427};
static const uint16_t kTvbgExt1132[] = {3547,1741,460,427,427,460,427,1314,460,427,460,1314,427,460,427,1314,460,427,427,460,427,1314,460,427,493,394,460,1314,460,1314,460,427,427,460,427,460,427,427,460,427,460,427,460,427,427,460,427,1314,460,427,460,1314,427,460,427,427,460,427,460,1314,427,460,460,1281,493,427,427,460,427,460,427,427,460,427,460,427,427,460,427,460,427,427,460,1314,460,427,427,460,427,460,427,1314,460,427,427,460,427,460,427,65535,3547,1741,460,427,427,460,427,1314,460,427,460,1314,427,460,427,1314,460,427,427,460,427,1314,493,427,460,427,427,1346,427,1314,460,427,460,427,427,460,427,460,427,427,460,427,460,427,427,460,427,1314,460,427,460,1314,427,460,427,427,460,427,493,1281,460,460,427,1314,460,427,427,460,427,460,427,427,460,427,460,427,427,460,427,460,427,460,427,1314,460,427,427,460,427,460,427,1314,460,427,427,460,460,427,460};
static const uint16_t kTvbgExt1133[] = {9524,4860,591,624,591,624,591,624,591,624,591,624,591,624,591,1839,591,1839,591,1839,591,1839,591,1839,591,1806,624,1806,624,1839,624,558,624,591,624,624,591,1806,624,1806,624,591,624,591,624,591,624,624,591,624,591,1806,690,525,624,624,591,1806,624,1806,624,1806,624,1806,624,1806,624,42626,9688,2430,624,65535,9622,2430,657};
static const uint16_t kTvbgExt1134[] = {1300,400,1250,450,400,1200,1300,400,1250,450,400,1200,450,1250,400,1250,450,1250,400,1250,450,1200,1300};
static const uint16_t kTvbgExt1135[] = {9000,4500,560,1690,560,1690,560,1690,560,1690,560,1690,560,1690,560,1690,560,1690,560,560,560,560,560,560,560,560,560,560,560,560,560,560,560,560,560,1690,560,1690,560,1690,560,560,560,560,560,560,560,560,560,560,560,560,560,560,560,560,560,1690,560,1690,560,1690,560,1690,560,1690,560};
static const uint16_t kTvbgExt1136[] = {9000,4500,560,1690,560,1690,560,1690,560,1690,560,1690,560,560,560,1690,560,1690,560,560,560,560,560,560,560,560,560,560,560,1690,560,560,560,560,560,1690,560,1690,560,1690,560,1690,560,560,560,1690,560,1690,560,1690,560,560,560,560,560,560,560,560,560,1690,560,560,560,560,560,560,560};
static const TvbgExtRaw kTvbgExtendedRaw[] = {
  {"Samsung", "PN42C460B1D", "PowerOn", "harmony", 38, kTvbgExt0, 67},
  {"Philips", "43PFL5922", "PowerToggle", "harmony", 36, kTvbgExt1, 39},
  {"LG", "50PK550-UD", "PowerOff", "harmony", 38, kTvbgExt2, 71},
  {"LG", "50PK550-UD", "PowerOn", "harmony", 38, kTvbgExt3, 71},
  {"Sanyo", "PDP-42XS1", "PowerToggle", "harmony", 38, kTvbgExt4, 33},
  {"Loewe", "Xelos SL 32 HD", "PowerToggle", "harmony", 38, kTvbgExt5, 23},
  {"Sony", "XBR-65HX929", "PowerOff", "harmony", 40, kTvbgExt6, 25},
  {"Sony", "XBR-65HX929", "PowerOn", "harmony", 40, kTvbgExt7, 25},
  {"Sony", "XBR-65HX929", "PowerToggle", "harmony", 40, kTvbgExt8, 25},
  {"Vizio", "M3D470KD", "PowerOff", "harmony", 38, kTvbgExt9, 71},
  {"Vizio", "M3D470KD", "PowerOn", "harmony", 38, kTvbgExt10, 71},
  {"Digital Lifestyles", "FA2B-42323", "PowerToggle", "harmony", 38, kTvbgExt11, 71},
  {"AWA", "JTM32K212A-T", "PowerToggle", "harmony", 38, kTvbgExt12, 71},
  {"Denver", "DFT-702D", "PowerToggle", "harmony", 38, kTvbgExt13, 71},
  {"Loewe", "Xelos A 37 HD+ 100", "PowerToggle", "harmony", 36, kTvbgExt14, 23},
  {"Sharp", "LC-39LE440M", "PowerToggle", "harmony", 37, kTvbgExt15, 63},
  {"Panasonic", "TX-20LA70P", "PowerOff", "harmony", 36, kTvbgExt16, 99},
  {"Panasonic", "TX-20LA70P", "PowerOn", "harmony", 36, kTvbgExt17, 99},
  {"Panasonic", "TX-20LA70P", "PowerToggle", "harmony", 36, kTvbgExt18, 99},
  {"Sanyo", "CEM-2511VSU", "PowerToggle", "harmony", 38, kTvbgExt19, 71},
  {"AWA", "LC-47G58", "PowerToggle", "harmony", 38, kTvbgExt20, 71},
  {"Brothers Choice", "BW-32FR2HD", "PowerToggle", "harmony", 38, kTvbgExt21, 21},
  {"JVC", "LT-32FG5BU", "PowerOff", "harmony", 38, kTvbgExt22, 35},
  {"JVC", "LT-32FG5BU", "PowerOn", "harmony", 38, kTvbgExt23, 35},
  {"Philips", "48PFS8209", "PowerOff", "harmony", 36, kTvbgExt24, 23},
  {"Philips", "48PFS8209", "PowerOn", "harmony", 36, kTvbgExt25, 25},
  {"Grundig", "22 VLE 5421 BG", "PowerToggle", "harmony", 38, kTvbgExt26, 23},
  {"Medion", "MD-20076", "PowerToggle", "harmony", 38, kTvbgExt27, 21},
  {"Acer", "AT-2703", "PowerToggle", "harmony", 38, kTvbgExt28, 71},
  {"Telefunken", "S540C", "PowerToggle", "harmony", 38, kTvbgExt29, 23},
  {"Magnavox", "50ML8105D", "PowerToggle", "harmony", 36, kTvbgExt30, 67},
  {"Gateway", "GTW-L18M103", "PowerToggle", "harmony", 38, kTvbgExt31, 39},
  {"Palsonic", "6865-PFST", "PowerToggle", "harmony", 38, kTvbgExt32, 71},
  {"Logik", "L19DVDB10", "PowerToggle", "harmony", 38, kTvbgExt33, 71},
  {"Medion", "MD 31110", "PowerToggle", "harmony", 36, kTvbgExt34, 21},
  {"Toshiba", "65L350U", "PowerOff", "harmony", 38, kTvbgExt35, 71},
  {"Toshiba", "65L350U", "PowerOn", "harmony", 38, kTvbgExt36, 71},
  {"Daewoo", "DJ-4720", "PowerToggle", "harmony", 38, kTvbgExt37, 37},
  {"Rowa", "R-5128", "PowerToggle", "harmony", 38, kTvbgExt38, 91},
  {"ADL", "NCL-20PA", "PowerToggle", "harmony", 38, kTvbgExt39, 71},
  {"Electrohome", "33CC11", "PowerOff", "harmony", 32, kTvbgExt40, 33},
  {"Electrohome", "33CC11", "PowerOn", "harmony", 32, kTvbgExt41, 33},
  {"Electrohome", "33CC11", "PowerToggle", "harmony", 32, kTvbgExt42, 33},
  {"Konka", "LC47DT08AC", "PowerToggle", "harmony", 38, kTvbgExt43, 37},
  {"Conia", "C4230", "PowerToggle", "harmony", 35, kTvbgExt44, 33},
  {"Sharp", "LC-32M43U", "PowerOff", "harmony", 37, kTvbgExt45, 63},
  {"Sharp", "LC-32M43U", "PowerOn", "harmony", 37, kTvbgExt46, 63},
  {"Nubert", "OdinTest411", "PowerOff", "harmony", 38, kTvbgExt47, 71},
  {"Philips", "S0528.1ELA", "PowerOff", "harmony", 38, kTvbgExt48, 23},
  {"Philips", "S0528.1ELA", "PowerOn", "harmony", 38, kTvbgExt49, 25},
  {"Hitachi", "51F710G", "PowerOff", "harmony", 38, kTvbgExt50, 71},
  {"Hitachi", "51F710G", "PowerOn", "harmony", 38, kTvbgExt51, 71},
  {"Grundig", "32LXW82-8620 Dolby", "PowerOff", "harmony", 33, kTvbgExt52, 64},
  {"QMedia", "QLCLTA32AT06-AH-AT", "PowerToggle", "harmony", 38, kTvbgExt53, 71},
  {"Bush", "ITV-6600", "PowerOff", "harmony", 36, kTvbgExt54, 35},
  {"Bush", "ITV-6600", "PowerOn", "harmony", 36, kTvbgExt55, 35},
  {"Scott", "LCT-32SHA", "PowerToggle", "harmony", 38, kTvbgExt56, 71},
  {"Harman Kardon", "DL HT 40", "PowerOff", "harmony", 38, kTvbgExt57, 71},
  {"Harman Kardon", "DL HT 40", "PowerOn", "harmony", 38, kTvbgExt58, 71},
  {"Amoi", "LD-42VM6E", "PowerToggle", "harmony", 38, kTvbgExt59, 71},
  {"Zenith", "SR3289DT", "PowerToggle", "harmony", 40, kTvbgExt60, 67},
  {"Manhattan", "TFTV-201", "PowerToggle", "harmony", 38, kTvbgExt61, 21},
  {"SIGCUS", "SGC 49B", "PowerToggle", "harmony", 40, kTvbgExt62, 25},
  {"DreamVision", "Revolution 50", "PowerToggle", "harmony", 38, kTvbgExt63, 67},
  {"Salora", "GW-72R3", "PowerOff", "harmony", 38, kTvbgExt64, 96},
  {"Optipure", "OPT-42PDP", "PowerToggle", "harmony", 38, kTvbgExt65, 71},
  {"RCA", "TruFlat", "PowerToggle", "harmony", 41, kTvbgExt66, 51},
  {"Toshiba", "14DL74", "PowerToggle", "harmony", 38, kTvbgExt67, 71},
  {"Hyundai", "HQP421HR", "PowerToggle", "harmony", 38, kTvbgExt68, 71},
  {"Lenco", "TFT-711", "PowerToggle", "harmony", 38, kTvbgExt69, 25},
  {"Advent", "ADV-31L1", "PowerToggle", "harmony", 38, kTvbgExt70, 71},
  {"ProScan", "PS-27108", "PowerOff", "harmony", 57, kTvbgExt71, 51},
  {"ProScan", "PS-27108", "PowerOn", "harmony", 57, kTvbgExt72, 51},
  {"ProScan", "PS-27108", "PowerToggle", "harmony", 57, kTvbgExt73, 51},
  {"Infocus", "ST-60SP800", "PowerToggle", "harmony", 38, kTvbgExt74, 71},
  {"Gericom", "GTV 2301 Plus23", "PowerToggle", "harmony", 38, kTvbgExt75, 67},
  {"Insignia", "NS-LCD15", "PowerOff", "harmony", 38, kTvbgExt76, 71},
  {"Insignia", "NS-LCD15", "PowerOn", "harmony", 38, kTvbgExt77, 71},
  {"Polaroid", "PTV3915LED", "PowerToggle", "harmony", 38, kTvbgExt78, 71},
  {"KC", "KC32V1", "PowerOff", "harmony", 38, kTvbgExt79, 71},
  {"Nordmende", "N3202LB", "PowerToggle", "harmony", 38, kTvbgExt80, 71},
  {"Thomson", "21EX215T", "PowerOff", "harmony", 34, kTvbgExt81, 25},
  {"Thomson", "21EX215T", "PowerOn", "harmony", 34, kTvbgExt82, 25},
  {"Asus", "22T1E", "PowerToggle", "harmony", 38, kTvbgExt83, 71},
  {"Daytek", "EPT-4202", "PowerToggle", "harmony", 38, kTvbgExt84, 51},
  {"Sansui", "TVS-2704A", "PowerOff", "harmony", 56, kTvbgExt85, 51},
  {"Sansui", "TVS-2704A", "PowerOn", "harmony", 56, kTvbgExt86, 51},
  {"Sansui", "TVS-2704A", "PowerToggle", "harmony", 56, kTvbgExt87, 51},
  {"Hisense", "32H5500F", "PowerOff", "harmony", 38, kTvbgExt88, 71},
  {"Hisense", "32H5500F", "PowerOn", "harmony", 38, kTvbgExt89, 71},
  {"Pioneer", "L55USD14N", "PowerToggle", "harmony", 40, kTvbgExt90, 67},
  {"Panasonic", "TC-68D90A", "PowerToggle", "harmony", 38, kTvbgExt91, 99},
  {"JVC", "LT-26HG22U", "PowerToggle", "harmony", 38, kTvbgExt92, 67},
  {"Vimax", "SPH4219P", "PowerToggle", "harmony", 38, kTvbgExt93, 71},
  {"Planar", "PDP 42HD", "PowerOff", "harmony", 38, kTvbgExt94, 71},
  {"Planar", "PDP 42HD", "PowerOn", "harmony", 38, kTvbgExt95, 71},
  {"Planar", "PDP 42HD", "PowerToggle", "harmony", 38, kTvbgExt96, 71},
  {"Gateway", "GTW-L17M103", "PowerToggle", "harmony", 38, kTvbgExt97, 71},
  {"Philips", "19PFL3403/10", "PowerOn", "harmony", 36, kTvbgExt98, 23},
  {"Pioneer", "PRO-1150HD", "PowerOff", "harmony", 40, kTvbgExt99, 67},
  {"Pioneer", "PRO-1150HD", "PowerOn", "harmony", 40, kTvbgExt100, 67},
  {"RCA", "P60752EB", "PowerOff", "harmony", 56, kTvbgExt101, 51},
  {"RCA", "P60752EB", "PowerOn", "harmony", 56, kTvbgExt102, 51},
  {"RCA", "P60752EB", "PowerToggle", "harmony", 56, kTvbgExt103, 51},
  {"Panasonic", "TC-68GS71A", "PowerOff", "harmony", 38, kTvbgExt104, 99},
  {"Panasonic", "TC-68GS71A", "PowerOn", "harmony", 38, kTvbgExt105, 99},
  {"Hannspree", "HSG1077", "PowerToggle", "harmony", 38, kTvbgExt106, 71},
  {"Philips", "21PT2683/58", "PowerOn", "harmony", 38, kTvbgExt107, 23},
  {"Sharp", "LC-20B6U-S", "PowerToggle", "harmony", 36, kTvbgExt108, 63},
  {"Senzu", "LD2400", "PowerToggle", "harmony", 38, kTvbgExt109, 71},
  {"Philips", "32PW8506/12R", "PowerOn", "harmony", 36, kTvbgExt110, 39},
  {"Teac", "PLMSDM1060", "PowerToggle", "harmony", 37, kTvbgExt111, 51},
  {"Videotree", "Videospa", "PowerToggle", "harmony", 38, kTvbgExt112, 71},
  {"Akai", "PT-46DL", "PowerToggle", "harmony", 38, kTvbgExt113, 71},
  {"SEG", "Vermont", "PowerToggle", "harmony", 38, kTvbgExt114, 71},
  {"Sylvania", "6626LCT", "PowerToggle", "harmony", 37, kTvbgExt115, 51},
  {"Metz", "Spectral-MF PIP 72TF80", "PowerOff", "harmony", 38, kTvbgExt116, 47},
  {"Medion", "MD-30058", "PowerToggle", "harmony", 38, kTvbgExt117, 71},
  {"Finnsat", "FTV-32CTS", "PowerOff", "harmony", 38, kTvbgExt118, 35},
  {"Finnsat", "FTV-32CTS", "PowerOn", "harmony", 38, kTvbgExt119, 35},
  {"Finnsat", "FTV-32CTS", "PowerToggle", "harmony", 38, kTvbgExt120, 35},
  {"ByD:sign", "LW-1905DWE", "PowerToggle", "harmony", 38, kTvbgExt121, 71},
  {"BenQ", "50RW6500", "PowerToggle", "harmony", 38, kTvbgExt122, 71},
  {"Saba", "T7078 TM", "PowerOn", "harmony", 34, kTvbgExt123, 25},
  {"Electrohome", "66CF03", "PowerToggle", "harmony", 38, kTvbgExt124, 27},
  {"Centrex", "CTFT-1910", "PowerToggle", "harmony", 38, kTvbgExt125, 71},
  {"Conrac", "4042 CD", "PowerToggle", "harmony", 36, kTvbgExt126, 23},
  {"HDChamp", "M10", "PowerToggle", "harmony", 38, kTvbgExt127, 71},
  {"Northern Star", "NS-PLA-42", "PowerToggle", "harmony", 38, kTvbgExt128, 71},
  {"Marantz", "LC-4602E", "PowerToggle", "harmony", 38, kTvbgExt129, 67},
  {"Grundig", "SE-7216 DOLBY", "PowerToggle", "harmony", 35, kTvbgExt130, 64},
  {"D-Boss", "P42SX-SP10", "PowerToggle", "harmony", 38, kTvbgExt131, 71},
  {"Metz", "Linea 42 LED 100", "PowerToggle", "harmony", 38, kTvbgExt132, 41},
  {"AEG", "CTV-4867 LCD", "PowerToggle", "harmony", 38, kTvbgExt133, 71},
  {"Fujitsu", "MYRICA V30-1", "PowerToggle", "harmony", 38, kTvbgExt134, 71},
  {"Firstline", "FS-3201MHI", "PowerToggle", "harmony", 38, kTvbgExt135, 71},
  {"Zenith", "C-27V22", "PowerOff", "harmony", 39, kTvbgExt136, 43},
  {"Zenith", "C-27V22", "PowerOn", "harmony", 39, kTvbgExt137, 43},
  {"Medion", "MD-7066", "PowerOn", "harmony", 38, kTvbgExt138, 25},
  {"Sharp", "LC-46XJ1", "PowerToggle", "harmony", 38, kTvbgExt139, 99},
  {"TruTech", "T2000-FT", "PowerToggle", "harmony", 38, kTvbgExt140, 71},
  {"DAIJITSU", "LCD32HWA", "PowerToggle", "harmony", 38, kTvbgExt141, 71},
  {"Medion", "MD-40855", "PowerToggle", "harmony", 38, kTvbgExt142, 23},
  {"Haier", "L26A8A-A1", "PowerToggle", "harmony", 38, kTvbgExt143, 73},
  {"ViewSonic", "N3766W", "PowerToggle", "harmony", 38, kTvbgExt144, 67},
  {"Sharp", "37AM-23S", "PowerOff", "harmony", 36, kTvbgExt145, 63},
  {"Sharp", "37AM-23S", "PowerOn", "harmony", 36, kTvbgExt146, 63},
  {"Akai", "PDP-42Z5TA", "PowerToggle", "harmony", 38, kTvbgExt147, 71},
  {"LETV", "Max3-65", "PowerToggle", "harmony", 38, kTvbgExt148, 71},
  {"NEC", "LCD-3735WXM", "PowerToggle", "harmony", 38, kTvbgExt149, 37},
  {"Medion", "MD-30632", "PowerToggle", "harmony", 38, kTvbgExt150, 71},
  {"ProScan", "pled2243b", "PowerToggle", "harmony", 38, kTvbgExt151, 71},
  {"Kendo", "LC 11 S 81 FHD", "PowerToggle", "harmony", 38, kTvbgExt152, 21},
  {"Sharp", "LC-22AD1E", "PowerOff", "harmony", 36, kTvbgExt153, 63},
  {"Sharp", "LC-22AD1E", "PowerOn", "harmony", 36, kTvbgExt154, 63},
  {"Tevion", "LCD-3208ID", "PowerToggle", "harmony", 38, kTvbgExt155, 71},
  {"Thomson", "52FE9234", "PowerToggle", "harmony", 34, kTvbgExt156, 25},
  {"Hisense", "50H6SG", "PowerOn", "harmony", 38, kTvbgExt157, 71},
  {"NuVision", "NVU65FX5", "PowerToggle", "harmony", 36, kTvbgExt158, 61},
  {"Teac", "CT-M6811", "PowerToggle", "harmony", 38, kTvbgExt159, 73},
  {"Konka", "A-2491U", "PowerToggle", "harmony", 38, kTvbgExt160, 91},
  {"Viore", "PLC7V96", "PowerToggle", "harmony", 38, kTvbgExt161, 71},
  {"Telefunken", "D40F280N4CW", "PowerToggle", "harmony", 36, kTvbgExt162, 19},
  {"Sanyo", "PLV-55WM1", "PowerToggle", "harmony", 38, kTvbgExt163, 71},
  {"Applied", "UB32J", "PowerToggle", "harmony", 38, kTvbgExt164, 71},
  {"Metz", "70TM70", "PowerToggle", "harmony", 38, kTvbgExt165, 41},
  {"Magnavox", "37MF-337B/37", "PowerOff", "harmony", 36, kTvbgExt166, 37},
  {"ViewSonic", "N4290P-AU", "PowerToggle", "harmony", 36, kTvbgExt167, 65},
  {"Denver", "DFT-4219", "PowerToggle", "harmony", 38, kTvbgExt168, 71},
  {"Orion", "20AR", "PowerToggle", "harmony", 38, kTvbgExt169, 71},
  {"Xoro", "HTL1346", "PowerToggle", "harmony", 38, kTvbgExt170, 71},
  {"Nordmende", "Prestige 72", "PowerOff", "harmony", 44, kTvbgExt171, 23},
  {"ProScan", "PLED5038-B-UHDSM", "PowerToggle", "harmony", 38, kTvbgExt172, 71},
  {"ELECTRIC MIRROR", "NOR-156-MS-BS/BK/PS*", "PowerOff", "harmony", 38, kTvbgExt173, 71},
  {"ELECTRIC MIRROR", "NOR-156-MS-BS/BK/PS*", "PowerOn", "harmony", 38, kTvbgExt174, 71},
  {"Philips", "29PT5324/01R", "PowerOff", "harmony", 38, kTvbgExt175, 23},
  {"Philips", "29PT5324/01R", "PowerOn", "harmony", 38, kTvbgExt176, 25},
  {"Sharp", "LC-52EX5", "PowerToggle", "harmony", 36, kTvbgExt177, 99},
  {"Ytawai", "YTA-2826", "PowerToggle", "harmony", 38, kTvbgExt178, 71},
  {"Jensen", "JE3213AC", "PowerToggle", "harmony", 38, kTvbgExt179, 71},
  {"Voxson", "VLCD32-BN", "PowerToggle", "harmony", 38, kTvbgExt180, 71},
  {"Mitsubishi", "CT-15MS1ETX", "PowerOff", "harmony", 33, kTvbgExt181, 33},
  {"Mitsubishi", "CT-15MS1ETX", "PowerOn", "harmony", 33, kTvbgExt182, 33},
  {"Mitsubishi", "CT-15MS1ETX", "PowerToggle", "harmony", 33, kTvbgExt183, 33},
  {"Nordmende", "FHD4302", "PowerToggle", "harmony", 38, kTvbgExt184, 71},
  {"Samsung", "MD59-00339A", "PowerOff", "harmony", 38, kTvbgExt185, 67},
  {"Samsung", "MD59-00339A", "PowerOn", "harmony", 38, kTvbgExt186, 67},
  {"Samsung", "MD59-00339A", "PowerToggle", "harmony", 38, kTvbgExt187, 67},
  {"Loewe", "CONNECT  32", "PowerOff", "harmony", 38, kTvbgExt188, 23},
  {"Loewe", "CONNECT  32", "PowerOn", "harmony", 38, kTvbgExt189, 21},
  {"Digimate", "DGL26", "PowerToggle", "harmony", 38, kTvbgExt190, 71},
  {"ITT", "IFB-485", "PowerToggle", "harmony", 38, kTvbgExt191, 71},
  {"SkyWorth", "29T68HD", "PowerToggle", "harmony", 38, kTvbgExt192, 71},
  {"Orion", "TV22LB840", "PowerToggle", "harmony", 38, kTvbgExt193, 67},
  {"BenQ", "SE 2241", "PowerToggle", "harmony", 38, kTvbgExt194, 71},
  {"Citizen", "C-15604D", "PowerToggle", "harmony", 38, kTvbgExt195, 71},
  {"Thorn", "65THL3DS1", "PowerToggle", "harmony", 38, kTvbgExt196, 71},
  {"Hannspree", "JT01-32E1-000G", "PowerToggle", "harmony", 38, kTvbgExt197, 71},
  {"AV Toolbox", "TV-4000", "PowerToggle", "harmony", 38, kTvbgExt198, 71},
  {"Hisense", "H45N5750", "PowerToggle", "harmony", 38, kTvbgExt199, 71},
  {"Magnavox", "42MF230A/37", "PowerToggle", "harmony", 36, kTvbgExt200, 21},
  {"NEC", "ST-6350", "PowerToggle", "harmony", 38, kTvbgExt201, 71},
  {"ILO", "ILO-2600", "PowerToggle", "harmony", 38, kTvbgExt202, 71},
  {"Teac", "CT-F5120SL", "PowerToggle", "harmony", 38, kTvbgExt203, 37},
  {"Magnavox", "37MF110A", "PowerToggle", "harmony", 38, kTvbgExt204, 21},
  {"Grundig", "GLED1907HD", "PowerToggle", "harmony", 38, kTvbgExt205, 71},
  {"Amazon", "Element Fire TV", "PowerOff", "harmony", 38, kTvbgExt206, 71},
  {"Amazon", "Element Fire TV", "PowerOn", "harmony", 38, kTvbgExt207, 71},
  {"Net TV", "DTV-29", "PowerToggle", "harmony", 38, kTvbgExt208, 51},
  {"DEC", "T-2681", "PowerToggle", "harmony", 38, kTvbgExt209, 91},
  {"AOC", "EN-7500", "PowerToggle", "harmony", 38, kTvbgExt210, 71},
  {"JVC", "LT-32N386A", "PowerToggle", "harmony", 38, kTvbgExt211, 71},
  {"Advent", "Q-1435A", "PowerToggle", "harmony", 35, kTvbgExt212, 33},
  {"Yamaha", "RX-V1083 (Zone 2)", "PowerOff", "harmony", 38, kTvbgExt213, 71},
  {"Yamaha", "RX-V1083 (Zone 2)", "PowerOn", "harmony", 38, kTvbgExt214, 71},
  {"Yamaha", "RX-V1083 (Zone 2)", "PowerToggle", "harmony", 38, kTvbgExt215, 71},
  {"Tevion", "TV-4250", "PowerToggle", "harmony", 38, kTvbgExt216, 71},
  {"Metz", "55TH68", "PowerToggle", "harmony", 38, kTvbgExt217, 47},
  {"Akai", "CT-2114", "PowerToggle", "harmony", 38, kTvbgExt218, 73},
  {"Daewoo", "DMQ-2035", "PowerToggle", "harmony", 38, kTvbgExt219, 37},
  {"Loewe", "ART 40 UHD", "PowerOff", "harmony", 36, kTvbgExt220, 23},
  {"Loewe", "ART 40 UHD", "PowerOn", "harmony", 36, kTvbgExt221, 21},
  {"Sony", "XDM-F4600Q", "PowerOff", "harmony", 40, kTvbgExt222, 41},
  {"Sony", "XDM-F4600Q", "PowerOn", "harmony", 40, kTvbgExt223, 41},
  {"Sony", "XDM-F4600Q", "PowerToggle", "harmony", 40, kTvbgExt224, 41},
  {"Bush", "6690D", "PowerToggle", "harmony", 36, kTvbgExt225, 27},
  {"TruTech", "PLV-16320", "PowerToggle", "harmony", 38, kTvbgExt226, 71},
  {"Fujitsu-Siemens", "MYRICA P50", "PowerToggle", "harmony", 38, kTvbgExt227, 71},
  {"Akai", "CDT-21A", "PowerToggle", "harmony", 38, kTvbgExt228, 71},
  {"Sabre", "LCT-320BKA", "PowerToggle", "harmony", 38, kTvbgExt229, 71},
  {"Telefunken", "VPM-500FHD", "PowerToggle", "harmony", 38, kTvbgExt230, 71},
  {"Akai", "LCT-4216", "PowerToggle", "harmony", 38, kTvbgExt231, 71},
  {"ADL", "NLC-30PA", "PowerToggle", "harmony", 38, kTvbgExt232, 67},
  {"Bang & Olufsen", "3260-MST", "PowerOff", "harmony", 34, kTvbgExt233, 15},
  {"Bang & Olufsen", "3260-MST", "PowerOn", "harmony", 34, kTvbgExt234, 15},
  {"LG", "PA72G", "PowerToggle", "harmony", 38, kTvbgExt235, 71},
  {"mvm", "LCD3210HD", "PowerToggle", "harmony", 38, kTvbgExt236, 71},
  {"Mitsubishi", "MDT221WTF", "PowerToggle", "harmony", 38, kTvbgExt237, 37},
  {"Audiovox", "LCM-1700", "PowerToggle", "harmony", 38, kTvbgExt238, 21},
  {"TCL", "L55C1UDS", "PowerOff", "harmony", 38, kTvbgExt239, 51},
  {"TCL", "L55C1UDS", "PowerOn", "harmony", 38, kTvbgExt240, 51},
  {"Qumes", "Q-370WFH", "PowerToggle", "harmony", 38, kTvbgExt241, 67},
  {"Sagem", "AXIUM HD-D45", "PowerToggle", "harmony", 38, kTvbgExt242, 71},
  {"Panasonic", "TH-42PWD8GK", "PowerToggle", "harmony", 38, kTvbgExt243, 99},
  {"Philips", "29PT3323", "PowerOn", "harmony", 38, kTvbgExt244, 23},
  {"Akai", "CT-2135", "PowerToggle", "harmony", 38, kTvbgExt245, 51},
  {"Philips", "42FD9954", "PowerOff", "harmony", 36, kTvbgExt246, 37},
  {"Philips", "42FD9954", "PowerOn", "harmony", 36, kTvbgExt247, 39},
  {"Thomson", "21MG55F", "PowerOff", "harmony", 33, kTvbgExt248, 23},
  {"Hicon", "HL1501", "PowerToggle", "harmony", 38, kTvbgExt249, 71},
  {"iSymphony", "LC32IH60C", "PowerToggle", "harmony", 38, kTvbgExt250, 71},
  {"Hewlett Packard", "CPTOH-0710", "PowerOn", "harmony", 38, kTvbgExt251, 71},
  {"Hewlett Packard", "CPTOH-0710", "PowerToggle", "harmony", 38, kTvbgExt252, 71},
  {"Pantel", "PAN-320", "PowerOff", "harmony", 38, kTvbgExt253, 71},
  {"Pantel", "PAN-320", "PowerOn", "harmony", 38, kTvbgExt254, 71},
  {"Sony", "PVM-20L2", "PowerOff", "harmony", 38, kTvbgExt255, 19},
  {"Sony", "PVM-20L2", "PowerToggle", "harmony", 38, kTvbgExt256, 21},
  {"Element Electronics", "Roku TV", "PowerOff", "harmony", 38, kTvbgExt257, 135},
  {"Element Electronics", "Roku TV", "PowerOn", "harmony", 38, kTvbgExt258, 135},
  {"Salora", "LCD1514T", "PowerToggle", "harmony", 38, kTvbgExt259, 71},
  {"SkyWorth", "47L01HF", "PowerToggle", "harmony", 38, kTvbgExt260, 73},
  {"CAT", "CTS-3210", "PowerToggle", "harmony", 38, kTvbgExt261, 73},
  {"NEC", "P401", "PowerOff", "harmony", 38, kTvbgExt262, 37},
  {"NEC", "P401", "PowerOn", "harmony", 38, kTvbgExt263, 37},
  {"Humax", "LDE-HD32S", "PowerToggle", "harmony", 38, kTvbgExt264, 71},
  {"Citizen", "LT1960", "PowerToggle", "harmony", 38, kTvbgExt265, 71},
  {"Hewlett Packard", "LC-3200N", "PowerOff", "harmony", 36, kTvbgExt266, 65},
  {"Hewlett Packard", "LC-3200N", "PowerOn", "harmony", 36, kTvbgExt267, 67},
  {"Hewlett Packard", "LC-3200N", "PowerToggle", "harmony", 36, kTvbgExt268, 63},
  {"Cobolt", "CB2918TV", "PowerToggle", "harmony", 38, kTvbgExt269, 73},
  {"SkyWorth", "22LEATV", "PowerToggle", "harmony", 38, kTvbgExt270, 71},
  {"PCBANK", "PBM-240TW", "PowerToggle", "harmony", 38, kTvbgExt271, 71},
  {"Clatronic", "CTV-567", "PowerToggle", "harmony", 38, kTvbgExt272, 71},
  {"Baier", "LCD-27SL", "PowerToggle", "harmony", 38, kTvbgExt273, 21},
  {"RCA", "HDLP50W151", "PowerOff", "harmony", 57, kTvbgExt274, 51},
  {"RCA", "HDLP50W151", "PowerOn", "harmony", 57, kTvbgExt275, 51},
  {"RCA", "HDLP50W151", "PowerToggle", "harmony", 57, kTvbgExt276, 51},
  {"Memorex", "DT-1300-C", "PowerToggle", "harmony", 38, kTvbgExt277, 37},
  {"Palsonic", "TFTV325FL", "PowerToggle", "harmony", 38, kTvbgExt278, 71},
  {"Mitsui", "MTV4209LCD", "PowerToggle", "harmony", 38, kTvbgExt279, 71},
  {"Teco", "TL-3791RW", "PowerToggle", "harmony", 38, kTvbgExt280, 51},
  {"Samsung", "CN-723AP", "PowerToggle", "harmony", 38, kTvbgExt281, 73},
  {"Toshiba", "TD-Z701", "PowerToggle", "harmony", 38, kTvbgExt282, 71},
  {"VDA", "PowerTV", "PowerToggle", "harmony", 57, kTvbgExt283, 67},
  {"Sharp", "C-20T57", "PowerToggle", "harmony", 38, kTvbgExt284, 63},
  {"Samsung", "SYNCMASTER 150MP", "PowerToggle", "harmony", 38, kTvbgExt285, 43},
  {"Westinghouse", "LTV-27W2", "PowerToggle", "harmony", 38, kTvbgExt286, 71},
  {"Vision Quest", "LVQ-22HLA", "PowerToggle", "harmony", 38, kTvbgExt287, 71},
  {"SOYO", "MTPRTPT3229ABMS", "PowerToggle", "harmony", 38, kTvbgExt288, 71},
  {"Sceptre", "X37SV-Naga II", "PowerToggle", "harmony", 38, kTvbgExt289, 67},
  {"Denver", "DFT-2011", "PowerToggle", "harmony", 38, kTvbgExt290, 71},
  {"RCA", "SLD65A55RQ", "PowerToggle", "harmony", 38, kTvbgExt291, 71},
  {"Audiovox", "VOH683", "PowerToggle", "harmony", 38, kTvbgExt292, 71},
  {"Vision Quest", "LVQ-32HLR-FHD", "PowerToggle", "harmony", 38, kTvbgExt293, 71},
  {"Palsonic", "TFTV-480BK", "PowerOff", "harmony", 35, kTvbgExt294, 33},
  {"Palsonic", "TFTV-480BK", "PowerOn", "harmony", 35, kTvbgExt295, 33},
  {"Schaub Lorenz", "P1408 SPECTRA", "PowerToggle", "harmony", 38, kTvbgExt296, 91},
  {"Pyle", "PLVWR5.6TK", "PowerToggle", "harmony", 38, kTvbgExt297, 71},
  {"SILO", "LT-32SL601", "PowerToggle", "harmony", 38, kTvbgExt298, 71},
  {"Panasonic", "PC-29XF30R", "PowerToggle", "harmony", 58, kTvbgExt299, 47},
  {"Mitsui", "MTV2101PF", "PowerToggle", "harmony", 38, kTvbgExt300, 71},
  {"Artmedia", "FA1B-32Z", "PowerToggle", "harmony", 38, kTvbgExt301, 71},
  {"Conia", "CPDP4290", "PowerToggle", "harmony", 38, kTvbgExt302, 71},
  {"Polaroid", "43GSR4100KL", "PowerToggle", "harmony", 38, kTvbgExt303, 71},
  {"Vizio", "VMB070", "PowerToggle", "harmony", 38, kTvbgExt304, 71},
  {"Orion", "TV-812", "PowerToggle", "harmony", 38, kTvbgExt305, 71},
  {"Pioneer", "SD-T50W1/SL", "PowerOff", "harmony", 38, kTvbgExt306, 67},
  {"Pioneer", "SD-T50W1/SL", "PowerOn", "harmony", 38, kTvbgExt307, 67},
  {"Pioneer", "SD-T50W1/SL", "PowerToggle", "harmony", 38, kTvbgExt308, 67},
  {"TCL", "L32E9AD", "PowerToggle", "harmony", 34, kTvbgExt309, 25},
  {"RCA", "F27674BCFE1", "PowerOff", "harmony", 56, kTvbgExt310, 51},
  {"RCA", "F27674BCFE1", "PowerOn", "harmony", 56, kTvbgExt311, 51},
  {"RCA", "F27674BCFE1", "PowerToggle", "harmony", 38, kTvbgExt312, 71},
  {"Akai", "PDP-429X/SMS", "PowerToggle", "harmony", 38, kTvbgExt313, 67},
  {"Xyno", "47ECO10", "PowerToggle", "harmony", 38, kTvbgExt314, 71},
  {"Sanyo", "C-21M5", "PowerToggle", "harmony", 38, kTvbgExt315, 71},
  {"Akai", "AZ-4280FHDT4", "PowerToggle", "harmony", 38, kTvbgExt316, 71},
  {"Mitsubishi", "CT-2118 EST", "PowerToggle", "harmony", 40, kTvbgExt317, 21},
  {"Coby", "TF-TV2609", "PowerToggle", "harmony", 37, kTvbgExt318, 68},
  {"Thes", "THLTW42H98TD", "PowerToggle", "harmony", 38, kTvbgExt319, 71},
  {"Telefunken", "TLCD-40FHDB", "PowerToggle", "harmony", 38, kTvbgExt320, 71},
  {"Toshiba", "42-WP16C", "PowerToggle", "harmony", 38, kTvbgExt321, 71},
  {"AMX", "Phast", "PowerToggle", "harmony", 41, kTvbgExt322, 51},
  {"Grundig", "CUC-731KT", "PowerOff", "harmony", 35, kTvbgExt323, 42},
  {"Metz", "43TX96", "PowerToggle", "harmony", 39, kTvbgExt324, 49},
  {"Electrohome", "EH8055", "PowerToggle", "harmony", 38, kTvbgExt325, 73},
  {"NEC", "PX TUAN 01", "PowerOff", "harmony", 38, kTvbgExt326, 71},
  {"Fortec Star", "FLCD-15NA", "PowerToggle", "harmony", 38, kTvbgExt327, 71},
  {"Philips", "BDP3290B/12", "PowerToggle", "harmony", 36, kTvbgExt328, 33},
  {"Akai", "CT-2019A", "PowerToggle", "harmony", 38, kTvbgExt329, 71},
  {"Sanyo", "LCD32E30A", "PowerOff", "harmony", 38, kTvbgExt330, 71},
  {"Sanyo", "LCD32E30A", "PowerOn", "harmony", 38, kTvbgExt331, 71},
  {"Samsung", "UE55HU8200T", "PowerOff", "harmony", 38, kTvbgExt332, 67},
  {"Ad Notam", "MIRROR IMAGE TV 50.0", "PowerToggle", "harmony", 36, kTvbgExt333, 25},
  {"AOC", "A42W64AT4", "PowerToggle", "harmony", 38, kTvbgExt334, 21},
  {"Hitachi", "35TX69K", "PowerToggle", "harmony", 38, kTvbgExt335, 71},
  {"Crystal View", "CV-NNR-DVI", "PowerOff", "harmony", 38, kTvbgExt336, 25},
  {"Crystal View", "CV-NNR-DVI", "PowerOn", "harmony", 38, kTvbgExt337, 25},
  {"Auria", "EQ3299", "PowerToggle", "harmony", 38, kTvbgExt338, 71},
  {"Kogan", "KALED46BLSWC", "PowerToggle", "harmony", 38, kTvbgExt339, 71},
  {"Fujitsu", "P-SU4H30ES", "PowerToggle", "harmony", 36, kTvbgExt340, 47},
  {"Fujitsu", "P-42XTA51UBB", "PowerToggle", "harmony", 38, kTvbgExt341, 99},
  {"Memorex", "MLT-1532", "PowerToggle", "harmony", 38, kTvbgExt342, 71},
  {"Sharp", "28LF-96EC", "PowerToggle", "harmony", 38, kTvbgExt343, 19},
  {"Tevion", "TV-5530VT", "PowerToggle", "harmony", 38, kTvbgExt344, 21},
  {"Philips", "28CE1965", "PowerToggle", "harmony", 38, kTvbgExt345, 37},
  {"Chi Mei", "TL-42X7000D", "PowerToggle", "harmony", 38, kTvbgExt346, 71},
  {"Sony", "MFM-HT205", "PowerToggle", "harmony", 40, kTvbgExt347, 41},
  {"Aiwa", "C-1400EZ", "PowerToggle", "harmony", 38, kTvbgExt348, 87},
  {"Hyundai", "WTP-17", "PowerToggle", "harmony", 38, kTvbgExt349, 37},
  {"Neon", "N-2015", "PowerToggle", "harmony", 38, kTvbgExt350, 71},
  {"Disney", "C1310ATV", "PowerToggle", "harmony", 38, kTvbgExt351, 91},
  {"Baycrest", "HB-2059R", "PowerToggle", "harmony", 37, kTvbgExt352, 3},
  {"Neovia", "NEO-2005DT", "PowerToggle", "harmony", 38, kTvbgExt353, 21},
  {"Philips", "Fidelio B97/10", "PowerToggle", "harmony", 36, kTvbgExt354, 35},
  {"Grundig", "MW-82-3699", "PowerToggle", "harmony", 38, kTvbgExt355, 71},
  {"Grandin", "40LPT062", "PowerToggle", "harmony", 38, kTvbgExt356, 71},
  {"Schneider", "PLASMA-TV P42-5000", "PowerToggle", "harmony", 38, kTvbgExt357, 71},
  {"Easy Living", "EL-3212HD", "PowerOff", "harmony", 37, kTvbgExt358, 51},
  {"Hewlett Packard", "ENVY 32", "PowerToggle", "harmony", 38, kTvbgExt359, 71},
  {"SkyWorth", "40E2", "PowerToggle", "harmony", 38, kTvbgExt360, 73},
  {"Sansui", "SAL32HMA", "PowerToggle", "harmony", 38, kTvbgExt361, 71},
  {"Apex", "GB-65HD09W", "PowerToggle", "harmony", 38, kTvbgExt362, 71},
  {"Sherwood", "TL-1705W", "PowerOff", "harmony", 38, kTvbgExt363, 71},
  {"Sherwood", "TL-1705W", "PowerOn", "harmony", 38, kTvbgExt364, 71},
  {"Samsung", "LA40A550P1FXXY", "Power", "harmony", 38, kTvbgExt365, 4},
  {"Hugoson", "HU-2011", "PowerToggle", "harmony", 38, kTvbgExt366, 67},
  {"JVC", "7255EE", "PowerToggle", "harmony", 38, kTvbgExt367, 33},
  {"Curtis", "LCD3227A-2", "PowerToggle", "harmony", 38, kTvbgExt368, 71},
  {"Grundig", "G19LED", "PowerToggle", "harmony", 38, kTvbgExt369, 71},
  {"Sony", "RMT-B10BP", "PowerToggle", "harmony", 38, kTvbgExt370, 71},
  {"Konka", "K-2588C", "PowerToggle", "harmony", 38, kTvbgExt371, 37},
  {"AverTV Studio", "4.31.2.3", "PowerToggle", "harmony", 38, kTvbgExt372, 71},
  {"Brandt", "TX91", "PowerOn", "harmony", 33, kTvbgExt373, 23},
  {"Brandt", "TX91", "PowerToggle", "harmony", 33, kTvbgExt374, 23},
  {"Telefunken", "P356M", "PowerOff", "harmony", 33, kTvbgExt375, 23},
  {"Toshiba", "2835SF", "PowerToggle", "harmony", 38, kTvbgExt376, 71},
  {"Insignia", "NS-24D310NA17", "PowerOff", "harmony", 38, kTvbgExt377, 71},
  {"Insignia", "NS-24D310NA17", "PowerOn", "harmony", 38, kTvbgExt378, 71},
  {"LG", "TEST-7", "PowerToggle", "harmony", 38, kTvbgExt379, 67},
  {"Viore", "PLC7V95", "PowerToggle", "harmony", 38, kTvbgExt380, 71},
  {"IBM", "G78", "PowerToggle", "harmony", 38, kTvbgExt381, 47},
  {"Sagem", "Axium HD-32", "PowerToggle", "harmony", 38, kTvbgExt382, 67},
  {"Akai", "LC-E32WCHH", "PowerToggle", "harmony", 38, kTvbgExt383, 71},
  {"Hoher", "H20L30", "PowerOff", "harmony", 38, kTvbgExt384, 71},
  {"Hoher", "H20L30", "PowerOn", "harmony", 38, kTvbgExt385, 71},
  {"Samsung", "SL-10D10", "PowerOff", "harmony", 38, kTvbgExt386, 39},
  {"Samsung", "SL-10D10", "PowerOn", "harmony", 38, kTvbgExt387, 39},
  {"Samsung", "SL-10D10", "PowerToggle", "harmony", 38, kTvbgExt388, 39},
  {"Orion", "4400", "PowerToggle", "harmony", 38, kTvbgExt389, 71},
  {"Akai", "CT-1419PT", "PowerToggle", "harmony", 38, kTvbgExt390, 73},
  {"Daewoo", "DW-2420FH", "PowerToggle", "harmony", 38, kTvbgExt391, 71},
  {"Dell", "W4200HD", "PowerToggle", "harmony", 36, kTvbgExt392, 67},
  {"Philips", "19PFL3505D/F7", "Power", "harmony", 36, kTvbgExt393, 23},
  {"Palsonic", "76WS-HDA", "PowerOff", "harmony", 38, kTvbgExt394, 21},
  {"Firstline", "CT-7292", "PowerToggle", "harmony", 38, kTvbgExt395, 71},
  {"Sharp", "PN-E702", "PowerToggle", "harmony", 38, kTvbgExt396, 99},
  {"Konka", "K-2171E", "PowerToggle", "harmony", 38, kTvbgExt397, 37},
  {"Philips", "32PW5407/01", "PowerToggle", "harmony", 36, kTvbgExt398, 37},
  {"Sony", "MulticodeDevice1", "PowerOff", "harmony", 40, kTvbgExt399, 41},
  {"Sony", "MulticodeDevice1", "PowerOn", "harmony", 40, kTvbgExt400, 41},
  {"Sony", "MulticodeDevice1", "PowerToggle", "harmony", 40, kTvbgExt401, 41},
  {"Hitachi", "CT-2000S", "PowerToggle", "harmony", 44, kTvbgExt402, 53},
  {"Samsung", "43", "PowerOff", "harmony", 38, kTvbgExt403, 67},
  {"Samsung", "43", "PowerToggle", "harmony", 38, kTvbgExt404, 67},
  {"Akai", "CT-1404A", "PowerToggle", "harmony", 38, kTvbgExt405, 73},
  {"Protron", "PLTV-32", "PowerToggle", "harmony", 38, kTvbgExt406, 35},
  {"NuVision", "NVC-37HDU", "PowerOff", "harmony", 38, kTvbgExt407, 33},
  {"NuVision", "NVC-37HDU", "PowerOn", "harmony", 38, kTvbgExt408, 33},
  {"Philips", "DVP2850/94", "PowerToggle", "harmony", 36, kTvbgExt409, 35},
  {"Optima", "RD65", "PowerOff", "harmony", 38, kTvbgExt410, 71},
  {"Optima", "RD65", "PowerOn", "harmony", 38, kTvbgExt411, 71},
  {"Optima", "RD65", "PowerToggle", "harmony", 38, kTvbgExt412, 71},
  {"Seleco", "15SM322", "PowerOff", "harmony", 38, kTvbgExt413, 23},
  {"Symphonic", "CSTL1506", "PowerToggle", "harmony", 37, kTvbgExt414, 51},
  {"Pinnacle", "RC1124125/00", "PowerOff", "harmony", 38, kTvbgExt415, 29},
  {"Pinnacle", "RC1124125/00", "PowerOn", "harmony", 38, kTvbgExt416, 25},
  {"Gericom", "LA-750", "PowerToggle", "harmony", 38, kTvbgExt417, 71},
  {"Samsung", "le 32 a550 Test4", "Power", "harmony", 38, kTvbgExt418, 71},
  {"Fisher", "FTM-963 DK", "PowerToggle", "harmony", 32, kTvbgExt419, 33},
  {"JVC", "AV-42D30ES", "PowerOff", "harmony", 38, kTvbgExt420, 35},
  {"JVC", "AV-42D30ES", "PowerOn", "harmony", 38, kTvbgExt421, 35},
  {"JVC", "AV-42D30ES", "PowerToggle", "harmony", 38, kTvbgExt422, 35},
  {"Akai", "LC-A322WCHDE1", "PowerToggle", "harmony", 38, kTvbgExt423, 71},
  {"AudioSonic", "KM 2630", "PowerToggle", "harmony", 38, kTvbgExt424, 71},
  {"Olivetti", "LTV17P", "PowerToggle", "harmony", 38, kTvbgExt425, 71},
  {"Hanseatic", "LC 32-200S", "PowerToggle", "harmony", 38, kTvbgExt426, 71},
  {"Disney", "P1500LT", "PowerToggle", "harmony", 38, kTvbgExt427, 71},
  {"Synelec", "SV 4000", "PowerToggle", "harmony", 38, kTvbgExt428, 71},
  {"Park", "DCS-32006", "PowerToggle", "harmony", 38, kTvbgExt429, 71},
  {"Daytek", "LTV-3260HD", "PowerToggle", "harmony", 38, kTvbgExt430, 71},
  {"Thomson", "24WK25US", "PowerToggle", "harmony", 34, kTvbgExt431, 25},
  {"Centrios", "161-1029", "PowerToggle", "harmony", 38, kTvbgExt432, 71},
  {"Gemini", "PavarottiTest", "PowerToggle", "harmony", 38, kTvbgExt433, 67},
  {"Keymat", "KEPD3275", "PowerToggle", "harmony", 38, kTvbgExt434, 71},
  {"GPX", "TP4321B", "PowerToggle", "harmony", 38, kTvbgExt435, 71},
  {"ProScan", "PS20112", "PowerOff", "harmony", 56, kTvbgExt436, 51},
  {"ProScan", "PS20112", "PowerOn", "harmony", 56, kTvbgExt437, 51},
  {"BlueTinum", "BT-TFTV700", "PowerToggle", "harmony", 38, kTvbgExt438, 71},
  {"Samsung", "le32a550test3", "PowerToggle", "harmony", 38, kTvbgExt439, 67},
  {"Fujitsu", "P42-XTA51US", "PowerOff", "harmony", 38, kTvbgExt440, 99},
  {"Fujitsu", "P42-XTA51US", "PowerOn", "harmony", 38, kTvbgExt441, 99},
  {"Dell", "W3706MC", "PowerOff", "harmony", 36, kTvbgExt442, 65},
  {"Dell", "W3706MC", "PowerOn", "harmony", 36, kTvbgExt443, 65},
  {"JVC", "DLA-RS3100", "PowerOff", "harmony", 38, kTvbgExt444, 35},
  {"JVC", "DLA-RS3100", "PowerOn", "harmony", 38, kTvbgExt445, 35},
  {"Emprex", "HD-3701", "PowerToggle", "harmony", 38, kTvbgExt446, 71},
  {"DGTEC", "DG-HD22LCD", "PowerToggle", "harmony", 38, kTvbgExt447, 71},
  {"Scott", "HTS-4650D", "PowerToggle", "harmony", 38, kTvbgExt448, 71},
  {"Sansui", "LCT-37SD", "PowerToggle", "harmony", 38, kTvbgExt449, 71},
  {"Jamo", "HDP-4350", "PowerToggle", "harmony", 38, kTvbgExt450, 21},
  {"Visione", "VISLCD2408", "PowerToggle", "harmony", 38, kTvbgExt451, 71},
  {"Amitech", "19L-910", "PowerToggle", "harmony", 38, kTvbgExt452, 67},
  {"Humax", "LCD-2060", "PowerOff", "harmony", 38, kTvbgExt453, 39},
  {"Humax", "LCD-2060", "PowerOn", "harmony", 38, kTvbgExt454, 39},
  {"Grundig", "M72-105/9", "PowerOff", "harmony", 29, kTvbgExt455, 64},
  {"Akai", "PB-P42VIT", "PowerToggle", "harmony", 38, kTvbgExt456, 21},
  {"Admiral", "JSA-12300", "PowerToggle", "harmony", 38, kTvbgExt457, 71},
  {"Uniden", "TL-27WRA-W", "PowerToggle", "harmony", 38, kTvbgExt458, 35},
  {"Runco", "XP-65DHD", "PowerOff", "harmony", 38, kTvbgExt459, 21},
  {"Runco", "XP-65DHD", "PowerOn", "harmony", 38, kTvbgExt460, 23},
  {"Action", "ACN-5104", "PowerToggle", "harmony", 38, kTvbgExt461, 71},
  {"Konka", "KDL40GS518A", "PowerToggle", "harmony", 38, kTvbgExt462, 71},
  {"LG", "32-LX3DCS", "PowerToggle", "harmony", 38, kTvbgExt463, 71},
  {"SEG", "Darwin", "PowerToggle", "harmony", 38, kTvbgExt464, 21},
  {"Konka", "K-2987", "PowerToggle", "harmony", 38, kTvbgExt465, 37},
  {"Audiovox", "VE-700", "PowerToggle", "harmony", 38, kTvbgExt466, 71},
  {"Silva Schneider", "Scinema Box II", "PowerToggle", "harmony", 38, kTvbgExt467, 67},
  {"Digitex", "DTS-2104", "PowerToggle", "harmony", 38, kTvbgExt468, 91},
  {"QPVision", "QPV-42HD", "PowerToggle", "harmony", 38, kTvbgExt469, 71},
  {"Telefunken", "BS440", "PowerOff", "harmony", 44, kTvbgExt470, 23},
  {"Panasonic", "TX-25T2", "PowerToggle", "harmony", 38, kTvbgExt471, 99},
  {"GNR", "TV-200", "PowerToggle", "harmony", 38, kTvbgExt472, 71},
  {"Fisher", "HT-770", "PowerToggle", "harmony", 56, kTvbgExt473, 51},
  {"NEC", "NLT-15", "PowerOff", "harmony", 38, kTvbgExt474, 71},
  {"NEC", "NLT-15", "PowerOn", "harmony", 38, kTvbgExt475, 71},
  {"VD Tech", "TQT_01310", "PowerToggle", "harmony", 38, kTvbgExt476, 71},
  {"Akai", "CT-2167PT", "PowerToggle", "harmony", 38, kTvbgExt477, 23},
  {"Fujitsu", "P-50VHA20", "PowerToggle", "harmony", 38, kTvbgExt478, 99},
  {"Horizont", "51CTV-441DW", "PowerToggle", "harmony", 38, kTvbgExt479, 37},
  {"Akai", "CTG-2901E", "PowerToggle", "harmony", 38, kTvbgExt480, 37},
  {"Electrohome", "27E510", "PowerToggle", "harmony", 38, kTvbgExt481, 71},
  {"Matsui", "1476", "PowerToggle", "harmony", 38, kTvbgExt482, 71},
  {"Toshiba", "201R3F", "PowerToggle", "harmony", 38, kTvbgExt483, 71},
  {"Bose", "VIDEOWAVE", "PowerToggle", "harmony", 38, kTvbgExt484, 67},
  {"ProScan", "EP5085", "PowerToggle", "harmony", 38, kTvbgExt485, 71},
  {"Sim2", "Domino 55", "PowerOff", "harmony", 38, kTvbgExt486, 35},
  {"Sim2", "Domino 55", "PowerOn", "harmony", 38, kTvbgExt487, 35},
  {"Sim2", "Domino 55", "PowerToggle", "harmony", 38, kTvbgExt488, 35},
  {"BBK Electronics", "LT-2008S", "PowerOn", "harmony", 38, kTvbgExt489, 71},
  {"CAT", "CTS-1510", "PowerToggle", "harmony", 38, kTvbgExt490, 71},
  {"SVA", "VR20", "PowerToggle", "harmony", 38, kTvbgExt491, 71},
  {"Sony", "KLV-L32MRX1", "PowerToggle", "harmony", 40, kTvbgExt492, 25},
  {"Fisher", "FD-29LT1", "PowerToggle", "harmony", 38, kTvbgExt493, 52},
  {"Bluesky", "BL 5505 MTX", "PowerToggle", "harmony", 38, kTvbgExt494, 23},
  {"Palsonic", "3499M", "PowerToggle", "harmony", 38, kTvbgExt495, 71},
  {"Viano", "LCD37HD3D", "PowerToggle", "harmony", 38, kTvbgExt496, 71},
  {"iiyama", "ProLite C480T", "PowerToggle", "harmony", 38, kTvbgExt497, 67},
  {"Rank Arena", "RALD81HDA", "PowerToggle", "harmony", 38, kTvbgExt498, 71},
  {"Proton", "V-202R", "PowerToggle", "harmony", 38, kTvbgExt499, 37},
  {"Philips", "PS-1127C101", "PowerToggle", "harmony", 38, kTvbgExt500, 37},
  {"Sylvania", "SRT902A", "PowerToggle", "harmony", 38, kTvbgExt501, 71},
  {"Durabrand", "BH-1304D", "PowerToggle", "harmony", 38, kTvbgExt502, 91},
  {"Decktron", "DP-50", "PowerOff", "harmony", 38, kTvbgExt503, 37},
  {"Decktron", "DP-50", "PowerOn", "harmony", 38, kTvbgExt504, 37},
  {"Sharp", "25-H700", "PowerToggle", "harmony", 38, kTvbgExt505, 71},
  {"Hewlett Packard", "HSTND-3L01", "PowerToggle", "harmony", 38, kTvbgExt506, 71},
  {"Akai", "CFT-3090", "PowerToggle", "harmony", 38, kTvbgExt507, 71},
  {"Tote Vision", "CB-1900", "PowerToggle", "harmony", 38, kTvbgExt508, 71},
  {"GPX", "KL858S", "PowerToggle", "harmony", 38, kTvbgExt509, 71},
  {"Akai", "CT-T21P32S", "PowerToggle", "harmony", 38, kTvbgExt510, 21},
  {"ILO", "ILO-32HD", "PowerToggle", "harmony", 38, kTvbgExt511, 71},
  {"General Electric", "20GT374FB2", "PowerOff", "harmony", 38, kTvbgExt512, 71},
  {"General Electric", "20GT374FB2", "PowerOn", "harmony", 38, kTvbgExt513, 71},
  {"General Electric", "20GT374FB2", "PowerToggle", "harmony", 38, kTvbgExt514, 71},
  {"Clatronic", "CTV287F", "PowerToggle", "harmony", 38, kTvbgExt515, 19},
  {"Hwa-Son", "MGL", "PowerToggle", "harmony", 38, kTvbgExt516, 71},
  {"Conia", "C-2102", "PowerToggle", "harmony", 38, kTvbgExt517, 91},
  {"Universum", "FT-7191", "PowerOff", "harmony", 30, kTvbgExt518, 94},
  {"Albatron", "L17ATD", "PowerToggle", "harmony", 38, kTvbgExt519, 71},
  {"Toshiba", "32HL86GS", "PowerToggle", "harmony", 38, kTvbgExt520, 71},
  {"Black Diamond", "BLD-42F", "PowerOff", "harmony", 38, kTvbgExt521, 51},
  {"Black Diamond", "BLD-42F", "PowerOn", "harmony", 38, kTvbgExt522, 51},
  {"Black Diamond", "BLD-42F", "PowerToggle", "harmony", 38, kTvbgExt523, 51},
  {"Infocus", "TM-30A", "PowerOff", "harmony", 38, kTvbgExt524, 37},
  {"Infocus", "TM-30A", "PowerOn", "harmony", 38, kTvbgExt525, 37},
  {"Infocus", "TM-30A", "PowerToggle", "harmony", 38, kTvbgExt526, 37},
  {"LG", "CE29Q10ET", "PowerToggle", "harmony", 38, kTvbgExt527, 23},
  {"Gericom", "GTV-3702", "PowerToggle", "harmony", 38, kTvbgExt528, 99},
  {"Aquavision", "Genesis", "PowerOff", "harmony", 38, kTvbgExt529, 71},
  {"Aquavision", "Genesis", "PowerOn", "harmony", 38, kTvbgExt530, 71},
  {"Akai", "AK-4015UHD", "PowerToggle", "harmony", 38, kTvbgExt531, 71},
  {"Advent", "CR-2073A", "PowerToggle", "harmony", 38, kTvbgExt532, 73},
  {"Vision", "PM-4202", "PowerToggle", "harmony", 38, kTvbgExt533, 37},
  {"Dual", "TV-4385 PIP", "PowerToggle", "harmony", 35, kTvbgExt534, 81},
  {"Elekta", "TV-2893", "PowerToggle", "harmony", 38, kTvbgExt535, 37},
  {"Chunlan", "HY-SN06", "PowerToggle", "harmony", 38, kTvbgExt536, 91},
  {"Anam", "CK-29J00", "PowerToggle", "harmony", 38, kTvbgExt537, 37},
  {"LG", "Test1072013", "PowerToggle", "harmony", 38, kTvbgExt538, 71},
  {"Citizen", "JCTV-1583", "PowerToggle", "harmony", 38, kTvbgExt539, 67},
  {"SELTI", "MPD-4220A", "PowerToggle", "harmony", 38, kTvbgExt540, 23},
  {"I-Inc", "LC-42US", "PowerToggle", "harmony", 38, kTvbgExt541, 71},
  {"Akai", "CT2585F", "PowerToggle", "harmony", 38, kTvbgExt542, 71},
  {"Mitsubishi", "AM-2770", "PowerToggle", "harmony", 38, kTvbgExt543, 99},
  {"Matsui", "1440A", "PowerToggle", "harmony", 38, kTvbgExt544, 71},
  {"MT Logic", "LE-427119MT", "PowerToggle", "harmony", 38, kTvbgExt545, 71},
  {"Dual", "DL49U470P4CWH", "PowerToggle", "harmony", 36, kTvbgExt546, 21},
  {"Runco", "CX-40HD", "PowerOn", "harmony", 38, kTvbgExt547, 67},
  {"Konka", "A21SE090", "PowerToggle", "harmony", 38, kTvbgExt548, 71},
  {"Nokia", "VCN-620", "PowerToggle", "harmony", 36, kTvbgExt549, 63},
  {"SAGA", "19TC421BP", "PowerToggle", "harmony", 38, kTvbgExt550, 71},
  {"Hitachi", "20CX20B501", "PowerOff", "harmony", 38, kTvbgExt551, 71},
  {"Hitachi", "20CX20B501", "PowerOn", "harmony", 38, kTvbgExt552, 71},
  {"Hitachi", "20CX20B501", "PowerToggle", "harmony", 38, kTvbgExt553, 71},
  {"NEC", "CT-2011MH", "PowerToggle", "harmony", 38, kTvbgExt554, 71},
  {"Tevion", "TV 5540 VT", "PowerOn", "harmony", 38, kTvbgExt555, 25},
  {"JVC", "RS-840UD", "PowerOff", "harmony", 38, kTvbgExt556, 35},
  {"JVC", "RS-840UD", "PowerOn", "harmony", 38, kTvbgExt557, 35},
  {"Akai", "PDP-4249", "PowerToggle", "harmony", 38, kTvbgExt558, 71},
  {"Gateway", "GTW-P42M102", "PowerOff", "harmony", 37, kTvbgExt559, 51},
  {"Gateway", "GTW-P42M102", "PowerOn", "harmony", 37, kTvbgExt560, 51},
  {"Roku", "TestDeviceRTV", "PowerOff", "harmony", 38, kTvbgExt561, 135},
  {"Roku", "TestDeviceRTV", "PowerOn", "harmony", 38, kTvbgExt562, 135},
  {"Roku", "TestDeviceRTV", "PowerToggle", "harmony", 38, kTvbgExt563, 135},
  {"Audiovox", "AVT-975", "PowerToggle", "harmony", 38, kTvbgExt564, 73},
  {"Sony", "KDP-51WS656", "PowerOff", "harmony", 40, kTvbgExt565, 31},
  {"Sony", "KDP-51WS656", "PowerOn", "harmony", 40, kTvbgExt566, 31},
  {"Sony", "KDP-51WS656", "PowerToggle", "harmony", 40, kTvbgExt567, 31},
  {"SEG", "CTV-3321-100-SF-S", "PowerToggle", "harmony", 38, kTvbgExt568, 71},
  {"Epson", "PowerLite 5510", "PowerOff", "harmony", 38, kTvbgExt569, 29},
  {"Epson", "PowerLite 5510", "PowerOn", "harmony", 38, kTvbgExt570, 29},
  {"AVerMedia", "AVerTV Hybrid", "PowerToggle", "harmony", 38, kTvbgExt571, 71},
  {"Z Vision", "ZPI-4281H", "PowerToggle", "harmony", 38, kTvbgExt572, 71},
  {"RCA", "FKR488WR", "PowerOn", "harmony", 56, kTvbgExt573, 103},
  {"RCA", "FKR488WR", "PowerToggle", "harmony", 56, kTvbgExt574, 103},
  {"IO Data", "FTV-320H", "PowerToggle", "harmony", 38, kTvbgExt575, 139},
  {"General Electric", "27GT617", "PowerOff", "harmony", 56, kTvbgExt576, 103},
  {"Metz", "70-TB73", "PowerOff", "harmony", 38, kTvbgExt577, 47},
  {"Metz", "70-TB73", "PowerOn", "harmony", 38, kTvbgExt578, 47},
  {"Daewoo", "DMQ-28K3ST", "PowerToggle", "harmony", 38, kTvbgExt579, 73},
  {"Sony", "ICF-CD555TV", "PowerOff", "harmony", 40, kTvbgExt580, 41},
  {"AugustInt", "DA100C", "PowerToggle", "harmony", 38, kTvbgExt581, 71},
  {"Metz", "21-B31ME", "PowerToggle", "harmony", 38, kTvbgExt582, 73},
  {"Memorex", "MLT-1912", "PowerToggle", "harmony", 38, kTvbgExt583, 71},
  {"EVERVUE", "CabiTV CT-200", "PowerOff", "harmony", 38, kTvbgExt584, 71},
  {"EVERVUE", "CabiTV CT-200", "PowerOn", "harmony", 38, kTvbgExt585, 71},
  {"Hitachi", "CP-1280", "PowerToggle", "harmony", 38, kTvbgExt586, 71},
  {"Emerson", "TC-1972", "PowerToggle", "harmony", 38, kTvbgExt587, 73},
  {"LG", "hx350t", "PowerToggle", "harmony", 38, kTvbgExt588, 71},
  {"Mitsubishi", "LT-3780", "PowerToggle", "harmony", 32, kTvbgExt589, 67},
  {"Citizen", "JCTV1532", "PowerToggle", "harmony", 38, kTvbgExt590, 71},
  {"AudioSonic", "KT-8356", "PowerToggle", "harmony", 38, kTvbgExt591, 37},
  {"Citizen", "JCTV-3306", "PowerToggle", "harmony", 38, kTvbgExt592, 37},
  {"Panasonic", "PT-56WX336", "PowerToggle", "harmony", 38, kTvbgExt593, 99},
  {"Metz", "32TZ37", "PowerToggle", "harmony", 39, kTvbgExt594, 49},
  {"Polaroid", "PTV43174KILED", "PowerToggle", "harmony", 38, kTvbgExt595, 71},
  {"Flint", "FL-2827", "PowerToggle", "harmony", 38, kTvbgExt596, 71},
  {"Emerson", "M1325R", "PowerToggle", "harmony", 40, kTvbgExt597, 13},
  {"Techview", "PTS-W4200", "PowerToggle", "harmony", 38, kTvbgExt598, 71},
  {"General Electric", "8-2568", "PowerToggle", "harmony", 45, kTvbgExt599, 21},
  {"Marquant", "MCT-1494P2", "PowerToggle", "harmony", 38, kTvbgExt600, 71},
  {"Eizo", "GAWIN M-10", "PowerToggle", "harmony", 38, kTvbgExt601, 71},
  {"Broksonic", "CTVG-4563TCC", "PowerToggle", "harmony", 38, kTvbgExt602, 37},
  {"Audiovox", "FP2000", "PowerToggle", "harmony", 38, kTvbgExt603, 71},
  {"Hewlett Packard", "SLC-3760N", "PowerOff", "harmony", 36, kTvbgExt604, 75},
  {"Hewlett Packard", "SLC-3760N", "PowerOn", "harmony", 36, kTvbgExt605, 75},
  {"Hewlett Packard", "SLC-3760N", "PowerToggle", "harmony", 36, kTvbgExt606, 75},
  {"TCL", "AT-29901", "PowerToggle", "harmony", 38, kTvbgExt607, 37},
  {"Amitech", "32L-936", "PowerToggle", "harmony", 38, kTvbgExt608, 71},
  {"Marantz", "PV-6111", "PowerOff", "harmony", 38, kTvbgExt609, 99},
  {"Marantz", "PV-6111", "PowerOn", "harmony", 38, kTvbgExt610, 99},
  {"Tevion", "LCD4202", "PowerToggle", "harmony", 36, kTvbgExt611, 21},
  {"Digital Labs", "DT191SA", "PowerToggle", "harmony", 38, kTvbgExt612, 71},
  {"Salora", "21S41VT", "PowerToggle", "harmony", 38, kTvbgExt613, 71},
  {"iSymphony", "LED19iH50", "PowerToggle", "harmony", 38, kTvbgExt614, 67},
  {"NuVision", "52LEDLP", "PowerOff", "harmony", 36, kTvbgExt615, 63},
  {"NuVision", "52LEDLP", "PowerOn", "harmony", 36, kTvbgExt616, 65},
  {"Sharp", "CX-6376", "PowerToggle", "harmony", 36, kTvbgExt617, 51},
  {"ViewSonic", "2964GA-1", "PowerOff", "harmony", 38, kTvbgExt618, 71},
  {"ViewSonic", "2964GA-1", "PowerOn", "harmony", 38, kTvbgExt619, 71},
  {"ViewSonic", "2964GA-1", "PowerToggle", "harmony", 38, kTvbgExt620, 71},
  {"Sanyo", "21FST", "PowerToggle", "harmony", 38, kTvbgExt621, 71},
  {"DEC", "LCD17WHD", "PowerToggle", "harmony", 38, kTvbgExt622, 71},
  {"MirrorMedia", "MT42TNE-TTS", "PowerOff", "harmony", 38, kTvbgExt623, 71},
  {"MirrorMedia", "MT42TNE-TTS", "PowerOn", "harmony", 38, kTvbgExt624, 71},
  {"Batesias", "LM-2700", "PowerToggle", "harmony", 38, kTvbgExt625, 71},
  {"Life Fitness", "95XE", "PowerOff", "harmony", 38, kTvbgExt626, 5},
  {"Life Fitness", "95XE", "PowerOn", "harmony", 38, kTvbgExt627, 5},
  {"DMTech", "DML-4132W", "PowerOff", "harmony", 36, kTvbgExt628, 49},
  {"DMTech", "DML-4132W", "PowerOn", "harmony", 36, kTvbgExt629, 49},
  {"AudioSonic", "TL-3206TP", "PowerToggle", "harmony", 38, kTvbgExt630, 73},
  {"Magnum", "5520VT", "PowerToggle", "harmony", 36, kTvbgExt631, 21},
  {"TruTech", "PLV-16320VM", "PowerToggle", "harmony", 38, kTvbgExt632, 67},
  {"A1Display", "42", "PowerToggle", "harmony", 38, kTvbgExt633, 67},
  {"Fisher", "PC-300", "PowerToggle", "harmony", 40, kTvbgExt634, 21},
  {"Nakamichi", "LUMI-50HD", "PowerToggle", "harmony", 38, kTvbgExt635, 71},
  {"X4-Tech", "ZELO T8", "PowerToggle", "harmony", 38, kTvbgExt636, 71},
  {"Thomson", "40E91NF32", "PowerToggle", "harmony", 34, kTvbgExt637, 25},
  {"CAT", "CTS-3220", "PowerToggle", "harmony", 38, kTvbgExt638, 73},
  {"Sagem", "HD-L26", "PowerToggle", "harmony", 43, kTvbgExt639, 77},
  {"Admiral", "12324-09", "PowerToggle", "harmony", 39, kTvbgExt640, 43},
  {"TCL", "LCDTV-1726S", "PowerToggle", "harmony", 38, kTvbgExt641, 37},
  {"NEC", "ASPV32-AVT", "PowerOff", "harmony", 38, kTvbgExt642, 71},
  {"NEC", "ASPV32-AVT", "PowerOn", "harmony", 38, kTvbgExt643, 71},
  {"Citizen", "JCTV1546", "PowerToggle", "harmony", 38, kTvbgExt644, 73},
  {"Audiovox", "AVT-1498", "PowerToggle", "harmony", 38, kTvbgExt645, 73},
  {"Upstar", "P40EA8", "PowerToggle", "harmony", 38, kTvbgExt646, 71},
  {"Yamaha", "Yamaha13", "PowerOff", "harmony", 38, kTvbgExt647, 71},
  {"Yamaha", "Yamaha13", "PowerOn", "harmony", 38, kTvbgExt648, 71},
  {"Yamaha", "Yamaha13", "PowerToggle", "harmony", 38, kTvbgExt649, 71},
  {"Akai", "CTV-1422", "PowerToggle", "harmony", 38, kTvbgExt650, 73},
  {"Syntax-Brillian", "6501 mPB HDTV", "PowerOff", "harmony", 38, kTvbgExt651, 71},
  {"Syntax-Brillian", "6501 mPB HDTV", "PowerOn", "harmony", 38, kTvbgExt652, 71},
  {"Syntax-Brillian", "6501 mPB HDTV", "PowerToggle", "harmony", 38, kTvbgExt653, 71},
  {"Bush", "LCD-15W008HD", "PowerToggle", "harmony", 38, kTvbgExt654, 71},
  {"AVoL", "alt2260m", "PowerToggle", "harmony", 38, kTvbgExt655, 71},
  {"Haier", "29F5D-TA", "PowerToggle", "harmony", 38, kTvbgExt656, 71},
  {"Vision Quest", "PVQ-32VGB", "PowerToggle", "harmony", 38, kTvbgExt657, 71},
  {"Arcelik", "TV-2584", "PowerOn", "harmony", 38, kTvbgExt658, 23},
  {"Schaub Lorenz", "LT32-25607", "PowerToggle", "harmony", 38, kTvbgExt659, 71},
  {"Minerva", "MT-3712", "PowerToggle", "harmony", 38, kTvbgExt660, 37},
  {"Advent", "TS2766A", "PowerToggle", "harmony", 38, kTvbgExt661, 91},
  {"Dikom", "T70-W01C", "PowerToggle", "harmony", 38, kTvbgExt662, 71},
  {"DreamVision", "Odyssee 42", "PowerToggle", "harmony", 38, kTvbgExt663, 71},
  {"Akai", "PT-46DL30", "PowerOff", "harmony", 58, kTvbgExt664, 47},
  {"Akai", "PT-46DL30", "PowerToggle", "harmony", 58, kTvbgExt665, 47},
  {"GPX", "TE1380", "PowerToggle", "harmony", 38, kTvbgExt666, 71},
  {"Casio", "EV-1000", "PowerToggle", "harmony", 38, kTvbgExt667, 67},
  {"Curtis Mathes", "M2585RW", "PowerToggle", "harmony", 40, kTvbgExt668, 63},
  {"AudioSonic", "KMP-5188", "PowerToggle", "harmony", 38, kTvbgExt669, 71},
  {"IO Data", "LCD-TV194C", "PowerToggle", "harmony", 38, kTvbgExt670, 71},
  {"Gradiente", "TF-2951", "PowerToggle", "harmony", 38, kTvbgExt671, 71},
  {"Fairtec", "FTS-20 Vegas", "PowerToggle", "harmony", 38, kTvbgExt672, 71},
  {"SuperSonic", "SC-1331", "PowerToggle", "harmony", 38, kTvbgExt673, 71},
  {"Cornea Systems", "CT-1502T", "PowerToggle", "harmony", 36, kTvbgExt674, 63},
  {"Boigle", "LTV-3268", "PowerToggle", "harmony", 38, kTvbgExt675, 71},
  {"Magnasonic", "MLD-1525", "PowerToggle", "harmony", 38, kTvbgExt676, 71},
  {"Aiko", "A-3410", "PowerToggle", "harmony", 38, kTvbgExt677, 37},
  {"HCT", "HPP-42HCB", "PowerToggle", "harmony", 38, kTvbgExt678, 71},
  {"JVC", "LT-55MA875", "PowerToggle", "harmony", 38, kTvbgExt679, 71},
  {"SilverCrest", "22104-C/T", "PowerToggle", "harmony", 36, kTvbgExt680, 21},
  {"Radiotone", "TV-7100VT", "PowerToggle", "harmony", 38, kTvbgExt681, 21},
  {"Akai", "LCT-2060", "PowerToggle", "harmony", 38, kTvbgExt682, 19},
  {"DEC", "T-2511", "PowerToggle", "harmony", 38, kTvbgExt683, 37},
  {"RCA", "DPTM70R", "PowerToggle", "harmony", 38, kTvbgExt684, 71},
  {"Clatronic", "CTV-740", "PowerToggle", "harmony", 38, kTvbgExt685, 71},
  {"Norcent", "LT-3250", "PowerToggle", "harmony", 38, kTvbgExt686, 71},
  {"Elcot", "Kalaignar Tv", "PowerToggle", "harmony", 38, kTvbgExt687, 91},
  {"Westinghouse", "LTV-17V1", "PowerToggle", "harmony", 38, kTvbgExt688, 71},
  {"Curtis Mathes", "D2660", "PowerOff", "harmony", 56, kTvbgExt689, 103},
  {"Curtis Mathes", "D2660", "PowerOn", "harmony", 56, kTvbgExt690, 103},
  {"Transonic", "PDP4288", "PowerToggle", "harmony", 38, kTvbgExt691, 71},
  {"Vestel", "127 DMP PLAZMA", "PowerToggle", "harmony", 38, kTvbgExt692, 71},
  {"Jamo", "HDP 4250", "PowerOff", "harmony", 38, kTvbgExt693, 21},
  {"Jamo", "HDP 4250", "PowerOn", "harmony", 38, kTvbgExt694, 19},
  {"Gemini", "PavarottiQA", "PowerToggle", "harmony", 38, kTvbgExt695, 99},
  {"Marvel", "KSS-9111", "PowerToggle", "harmony", 38, kTvbgExt696, 71},
  {"Haier", "HT-2599", "PowerToggle", "harmony", 38, kTvbgExt697, 91},
  {"GVA", "GG6801AV", "PowerToggle", "harmony", 38, kTvbgExt698, 73},
  {"Schneider", "P42-4500", "PowerToggle", "harmony", 38, kTvbgExt699, 67},
  {"Fujitsu", "4209", "PowerOff", "harmony", 38, kTvbgExt700, 99},
  {"Fujitsu", "4209", "PowerOn", "harmony", 38, kTvbgExt701, 99},
  {"Fujitsu", "4209", "PowerToggle", "harmony", 38, kTvbgExt702, 99},
  {"TruTech", "PLV-1615T", "PowerToggle", "harmony", 38, kTvbgExt703, 71},
  {"Daewoo", "DTQ-1423FC", "PowerToggle", "harmony", 38, kTvbgExt704, 73},
  {"3B Technology", "VM-150AA", "PowerToggle", "harmony", 38, kTvbgExt705, 71},
  {"Denver", "DFT-506", "PowerToggle", "harmony", 38, kTvbgExt706, 71},
  {"National", "TC-1408R", "PowerToggle", "harmony", 34, kTvbgExt707, 47},
  {"GoVideo", "TA-2050", "PowerToggle", "harmony", 38, kTvbgExt708, 71},
  {"Signature 2000", "12037-06", "PowerToggle", "harmony", 39, kTvbgExt709, 45},
  {"Conia", "C-4200", "PowerToggle", "harmony", 38, kTvbgExt710, 71},
  {"Akai", "CTK-280", "PowerToggle", "harmony", 37, kTvbgExt711, 51},
  {"Philips", "30PF9946D/78", "PowerToggle", "harmony", 36, kTvbgExt712, 35},
  {"ByD:sign", "D-2012", "PowerToggle", "harmony", 38, kTvbgExt713, 33},
  {"Cornea Systems", "CT1503", "PowerToggle", "harmony", 38, kTvbgExt714, 71},
  {"Koss", "KLD-2700", "PowerToggle", "harmony", 38, kTvbgExt715, 71},
  {"Akai", "CT-1419A", "PowerToggle", "harmony", 38, kTvbgExt716, 73},
  {"DMTech", "DML-4126W", "PowerToggle", "harmony", 38, kTvbgExt717, 71},
  {"Epson", "LS-42P2", "PowerOff", "harmony", 38, kTvbgExt718, 67},
  {"Sanyo", "LED46XR113D", "PowerToggle", "harmony", 38, kTvbgExt719, 71},
  {"Emerson", "ETV-2901", "PowerToggle", "harmony", 38, kTvbgExt720, 91},
  {"Sensei", "SLT2019", "PowerToggle", "harmony", 38, kTvbgExt721, 71},
  {"Koss", "KLD-2000", "PowerToggle", "harmony", 38, kTvbgExt722, 71},
  {"ODYS", "Multi TV700 Move", "PowerToggle", "harmony", 38, kTvbgExt723, 71},
  {"Kruger&Matz", "KM0255UHD-S", "PowerToggle", "harmony", 38, kTvbgExt724, 51},
  {"Monivision", "PD-3231", "PowerToggle", "harmony", 38, kTvbgExt725, 71},
  {"ViewSonic", "VS10027-2M", "PowerToggle", "harmony", 38, kTvbgExt726, 71},
  {"Schneider", "TV-1003", "PowerToggle", "harmony", 38, kTvbgExt727, 21},
  {"AEG", "CTV 4858", "PowerToggle", "harmony", 38, kTvbgExt728, 71},
  {"abs", "ABS_8776", "KEY_POWER", "lirc", 38, kTvbgExt729, 87},
  {"acer", "Acer_Aspire_6530G_MCE", "KEY_POWER", "lirc", 38, kTvbgExt730, 76},
  {"acorp", "Acorp-878", "KEY_POWER", "lirc", 38, kTvbgExt731, 67},
  {"adb", "ADB_ICAN3000", "KEY_POWER", "lirc", 38, kTvbgExt732, 87},
  {"admiral", "admiral-G0014AJ", "KEY_POWER", "lirc", 38, kTvbgExt733, 31},
  {"ads", "ADS_Tech_Instant_TV_DVB-T", "KEY_POWER", "lirc", 38, kTvbgExt734, 67},
  {"ads", "ADS_Instant_TV_PCI", "KEY_POWER", "lirc", 38, kTvbgExt735, 67},
  {"aiwa", "AIWA_RC-ZVR02", "KEY_POWER", "lirc", 38, kTvbgExt736, 87},
  {"aiwa", "AWIA-RC-ZVR04", "KEY_POWER", "lirc", 38, kTvbgExt737, 67},
  {"akai", "Akai-RC-V22A-2", "KEY_POWER", "lirc", 38, kTvbgExt738, 67},
  {"akai", "Akai-RC-V23E", "KEY_POWER", "lirc", 38, kTvbgExt739, 67},
  {"akai", "Akai_RC-W212F", "KEY_POWER", "lirc", 36, kTvbgExt740, 67},
  {"akai", "Akai_RC-X121E", "KEY_POWER", "lirc", 38, kTvbgExt741, 67},
  {"akai", "Akai_TV", "KEY_POWER", "lirc", 38, kTvbgExt742, 26},
  {"aoc", "AOC_M19W531", "KEY_POWER", "lirc", 38, kTvbgExt743, 67},
  {"aristona", "RC_5525", "KEY_POWER", "lirc", 36, kTvbgExt744, 26},
  {"askey", "AS-218", "KEY_POWER", "lirc", 38, kTvbgExt745, 67},
  {"astro", "astro_ASR340", "KEY_POWER", "lirc", 38, kTvbgExt746, 67},
  {"asus", "ASUS_DigiMatrix", "KEY_POWER", "lirc", 38, kTvbgExt747, 51},
  {"asus", "ASUS_DigiMatrixMk2", "KEY_POWER", "lirc", 38, kTvbgExt748, 37},
  {"audiosonic", "audiosonic", "KEY_POWER", "lirc", 38, kTvbgExt749, 51},
  {"avermedia", "AVerMedia_RM-KV", "KEY_POWER", "lirc", 38, kTvbgExt750, 67},
  {"avermedia", "TVCapture98", "KEY_POWER", "lirc", 38, kTvbgExt751, 15},
  {"azbox", "AzBox_S700", "KEY_POWER", "lirc", 38, kTvbgExt752, 67},
  {"canon", "WL-D77", "KEY_POWER", "lirc", 38, kTvbgExt753, 67},
  {"cce", "TV-CCE", "KEY_POWER", "lirc", 38, kTvbgExt754, 67},
  {"chiro", "C-802", "KEY_POWER", "lirc", 40, kTvbgExt755, 26},
  {"cox", "Cox_ATLAS_DVR/PVR_5-DEVICE", "KEY_POWER", "lirc", 38, kTvbgExt756, 35},
  {"daewoo", "Visa", "KEY_POWER", "lirc", 38, kTvbgExt757, 35},
  {"daewoo", "VCR", "KEY_POWER", "lirc", 38, kTvbgExt758, 67},
  {"daewoo", "daewoo", "KEY_POWER", "lirc", 38, kTvbgExt759, 35},
  {"denon", "DENON_RC-1095", "KEY_POWER", "lirc", 38, kTvbgExt760, 99},
  {"denon", "DENON_RC-195", "KEY_POWER", "lirc", 38, kTvbgExt761, 31},
  {"denon", "denon_rc841", "KEY_POWER", "lirc", 38, kTvbgExt762, 31},
  {"durabrand", "Durabrand_PTV141", "KEY_POWER", "lirc", 38, kTvbgExt763, 67},
  {"e-tech", "FLY98", "KEY_POWER", "lirc", 38, kTvbgExt764, 87},
  {"echostar", "ECHOSTAR-119420", "KEY_POWER", "lirc", 56, kTvbgExt765, 35},
  {"echostar", "ECHOSTAR-119420", "POWER_OFF", "lirc", 56, kTvbgExt766, 35},
  {"echostar", "Echostar_DSB-616", "KEY_POWER", "lirc", 38, kTvbgExt767, 23},
  {"elite", "Elite_9361-3EL", "KEY_POWER", "lirc", 38, kTvbgExt768, 26},
  {"emerson", "emersontv", "KEY_POWER", "lirc", 38, kTvbgExt769, 67},
  {"entone", "ENTONE_URC-4021ABA1-006-R", "KEY_POWER", "lirc", 38, kTvbgExt770, 60},
  {"fortec", "Fortec_Lifetime", "KEY_POWER", "lirc", 38, kTvbgExt771, 67},
  {"free", "FREEBOX_REMOTE", "KEY_POWER", "lirc", 38, kTvbgExt772, 25},
  {"free", "Freebox_V5", "KEY_POWER", "lirc", 38, kTvbgExt773, 67},
  {"fuba", "ALPS", "KEY_POWER", "lirc", 38, kTvbgExt774, 67},
  {"galaxis", "Galaxis-RCMM", "KEY_POWER", "lirc", 38, kTvbgExt775, 67},
  {"ge", "TV-25CT511", "KEY_POWER", "lirc", 38, kTvbgExt776, 51},
  {"goldstar", "GoldStar-VCR", "KEY_POWER", "lirc", 38, kTvbgExt777, 67},
  {"gradiente", "GSD-100", "KEY_POWER", "lirc", 38, kTvbgExt778, 67},
  {"grundig", "RP25", "KEY_POWER", "lirc", 38, kTvbgExt779, 34},
  {"grundig", "RP75", "power", "lirc", 38, kTvbgExt780, 34},
  {"grundig", "TP_711", "KEY_POWER", "lirc", 38, kTvbgExt781, 22},
  {"grundig", "Grundig_TP_800_HOTEL", "KEY_POWER", "lirc", 32, kTvbgExt782, 22},
  {"harman_kardon", "Harman_Kardon_AVR25", "KEY_POWER", "lirc", 38, kTvbgExt783, 67},
  {"harting_helling", "H+H_8in1", "KEY_POWER", "lirc", 38, kTvbgExt784, 44},
  {"harting_helling", "H+H_8in1_SAT2", "KEY_POWER", "lirc", 38, kTvbgExt785, 67},
  {"hitachi", "Hitachi", "KEY_POWER", "lirc", 38, kTvbgExt786, 67},
  {"hitachi", "Hitachi_CLE-947", "KEY_POWER", "lirc", 38, kTvbgExt787, 67},
  {"hitachi", "Hitachi_CLU4341UG2", "KEY_POWER", "lirc", 38, kTvbgExt788, 67},
  {"hitachi", "HFTV", "KEY_POWER", "lirc", 38, kTvbgExt789, 33},
  {"hitachi", "Hitachi_VT-RM621A-VCR", "KEY_POWER", "lirc", 38, kTvbgExt790, 67},
  {"hitachi", "Hitachi_VT-RM783E", "POWER", "lirc", 38, kTvbgExt791, 67},
  {"hivion", "Hivion_SAT", "KEY_POWER", "lirc", 38, kTvbgExt792, 67},
  {"homecast", "Homecast_DVB-T", "KEY_POWER", "lirc", 38, kTvbgExt793, 67},
  {"hq", "HQ_RC_Univers25", "KEY_POWER", "lirc", 38, kTvbgExt794, 47},
  {"humax", "Humax_F1CI", "KEY_POWER", "lirc", 38, kTvbgExt795, 67},
  {"humax", "Humax-RC-536P", "KEY_POWER", "lirc", 38, kTvbgExt796, 67},
  {"humax", "HUMAX_RS-521", "KEY_POWER", "lirc", 38, kTvbgExt797, 67},
  {"ione", "ione_remote", "KEY_POWER", "lirc", 38, kTvbgExt798, 67},
  {"italtel", "italtel", "KEY_POWER", "lirc", 38, kTvbgExt799, 23},
  {"jerrold", "Jerrold_MRC_500", "KEY_POWER", "lirc", 38, kTvbgExt800, 11},
  {"jvc", "JvcDishPlayer500", "KEY_POWER", "lirc", 38, kTvbgExt801, 29},
  {"jvc", "JVC_6711R1P037A", "KEY_POWER", "lirc", 38, kTvbgExt802, 33},
  {"jvc", "JVC_4700", "KEY_POWER", "lirc", 38, kTvbgExt803, 35},
  {"jvc", "JVC_LP20303-009", "KEY_POWER", "lirc", 38, kTvbgExt804, 35},
  {"jvc", "jvc-lp20337-004-tv", "KEY_POWER", "lirc", 38, kTvbgExt805, 35},
  {"jvc", "LP20337-004-SAT-BIT", "KEY_POWER", "lirc", 38, kTvbgExt806, 67},
  {"jvc", "jvc-lp20465-005-vcr", "KEY_POWER", "lirc", 38, kTvbgExt807, 35},
  {"jvc", "JVC_LP21036-039", "KEY_POWER", "lirc", 38, kTvbgExt808, 35},
  {"jvc", "JVC_RM-SEEXA1R", "KEY_POWER", "lirc", 38, kTvbgExt809, 35},
  {"kaon", "Kaon_KSC-i260MCO", "KEY_POWER", "lirc", 38, kTvbgExt810, 67},
  {"kaon", "Kaon_KTF-I2001CO", "KEY_POWER", "lirc", 38, kTvbgExt811, 67},
  {"kawa", "KAWA_TV", "KEY_POWER", "lirc", 38, kTvbgExt812, 67},
  {"kendo", "kendo_RC-610", "KEY_POWER", "lirc", 38, kTvbgExt813, 67},
  {"khl", "REC-R3000", "KEY_POWER", "lirc", 38, kTvbgExt814, 67},
  {"kworld", "KWorld_VS-PRV-TV_7134SE", "KEY_POWER", "lirc", 38, kTvbgExt815, 67},
  {"leadtek", "RM-0007", "KEY_POWER", "lirc", 38, kTvbgExt816, 67},
  {"lexicon", "750-10978", "KEY_POWER", "lirc", 38, kTvbgExt817, 67},
  {"lg", "LG_6710T00009B", "KEY_POWER", "lirc", 38, kTvbgExt818, 67},
  {"lg", "LG.6710V00005G", "KEY_POWER", "lirc", 38, kTvbgExt819, 67},
  {"lg", "LG.6710V00049G", "POWER", "lirc", 38, kTvbgExt820, 26},
  {"lg", "LG_6711R1P070B_DVD", "KEY_POWER", "lirc", 38, kTvbgExt821, 67},
  {"lg", "LG_6711R1P072B-DVD", "KEY_POWER", "lirc", 38, kTvbgExt822, 67},
  {"lg", "LG_AKB33871420_for_TV-LCD_Mxx62D", "KEY_POWER", "lirc", 38, kTvbgExt823, 67},
  {"lg", "CC470TW", "KEY_POWER", "lirc", 38, kTvbgExt824, 67},
  {"lg", "LG_MKJ32022805_DVD", "KEY_POWER", "lirc", 38, kTvbgExt825, 67},
  {"lg", "MKJ40653802-STB", "KEY_POWER", "lirc", 38, kTvbgExt826, 67},
  {"lifetec", "Lifetec_LT4033", "KEY_POWER", "lirc", 38, kTvbgExt827, 25},
  {"loewe", "Loewe_150_TV", "KEY_POWER", "lirc", 38, kTvbgExt828, 129},
  {"loewe", "Loewe_150_VTR_NEC", "KEY_POWER", "lirc", 38, kTvbgExt829, 129},
  {"loewe", "Loewe_150_VTR_RC5", "KEY_POWER", "lirc", 38, kTvbgExt830, 129},
  {"loewe", "Loewe_150_VTR_NEC", "KEY_POWER", "lirc", 38, kTvbgExt831, 99},
  {"loewe", "Loewe_150_DVD", "KEY_POWER", "lirc", 38, kTvbgExt832, 44},
  {"loewe", "8500H", "KEY_POWER", "lirc", 38, kTvbgExt833, 67},
  {"lpi", "PCremote", "KEY_POWER", "lirc", 38, kTvbgExt834, 33},
  {"magnasonic", "MAGNASONIC_TV", "KEY_POWER", "lirc", 38, kTvbgExt835, 67},
  {"medion", "Medion_41666", "KEY_POWER", "lirc", 38, kTvbgExt836, 25},
  {"medion", "Medion_MD4689_NEC", "KEY_POWER", "lirc", 38, kTvbgExt837, 67},
  {"medion", "Medion_MD81035", "KEY_POWER", "lirc", 38, kTvbgExt838, 67},
  {"medion", "medion", "KEY_POWER", "lirc", 38, kTvbgExt839, 67},
  {"meliconi", "Meliconi_Speedy", "KEY_POWER", "lirc", 38, kTvbgExt840, 67},
  {"metronic", "SAT", "KEY_POWER", "lirc", 38, kTvbgExt841, 67},
  {"microsoft", "Xbox_MCE", "KEY_POWER", "lirc", 38, kTvbgExt842, 51},
  {"miro", "MIRO", "KEY_POWER", "lirc", 38, kTvbgExt843, 67},
  {"mitsubishi", "mitsubishi", "KEY_POWER", "lirc", 38, kTvbgExt844, 33},
  {"mitsubishi", "mitsubishi_tv", "KEY_POWER", "lirc", 38, kTvbgExt845, 33},
  {"mitsubishi", "TV", "KEY_POWER", "lirc", 40, kTvbgExt846, 33},
  {"motorola", "Motorola_DTH320-4", "KEY_POWER", "lirc", 38, kTvbgExt847, 67},
  {"motorola", "Motorola_VIP1510", "KEY_POWER", "lirc", 56, kTvbgExt848, 66},
  {"multi_canal", "Multi_Canal_DCC2000", "KEY_POWER", "lirc", 38, kTvbgExt849, 67},
  {"mustek", "Mustek_DVD_R_100_LM", "KEY_POWER", "lirc", 38, kTvbgExt850, 67},
  {"mvision", "Mvision_FCIS7000E+", "KEY_POWER", "lirc", 38, kTvbgExt851, 67},
  {"nec", "RC-1067E", "KEY_POWER", "lirc", 38, kTvbgExt852, 67},
  {"nec", "RC-1070E", "KEY_POWER", "lirc", 38, kTvbgExt853, 67},
  {"nec", "NEC_RD-409E", "KEY_POWER", "lirc", 38, kTvbgExt854, 67},
  {"nec", "NEC_RD-427E", "KEY_POWER", "lirc", 38, kTvbgExt855, 67},
  {"now_broadband_tv", "NOW_Broadband_TV", "KEY_POWER", "lirc", 38, kTvbgExt856, 67},
  {"nse", "NSE_URC20-C8", "KEY_POWER", "lirc", 38, kTvbgExt857, 99},
  {"oceanic", "oceanic", "KEY_POWER", "lirc", 38, kTvbgExt858, 67},
  {"one_for_all", "OneForAll_URC-2510(12341)", "KEY_POWER", "lirc", 38, kTvbgExt859, 33},
  {"one_for_all", "urc6012-1", "KEY_POWER", "lirc", 38, kTvbgExt860, 43},
  {"one_for_all", "urc6012-2", "KEY_POWER", "lirc", 38, kTvbgExt861, 33},
  {"one_for_all", "URC-6131nwB00_VCR_0695", "KEY_POWER", "lirc", 38, kTvbgExt862, 67},
  {"one_for_all", "URC-7562", "KEY_POWER", "lirc", 38, kTvbgExt863, 67},
  {"one_for_all", "One_for_All_URC-7830", "KEY_POWER", "lirc", 38, kTvbgExt864, 42},
  {"one_for_all", "One-For-All_URC-8910", "KEY_POWER", "lirc", 38, kTvbgExt865, 51},
  {"onkyo", "Onkyo_RC-710M", "KEY_POWER", "lirc", 38, kTvbgExt866, 67},
  {"onkyo", "Onkyo_RC-710M", "POWER_OFF", "lirc", 38, kTvbgExt867, 67},
  {"pace", "DIGIBOX", "power", "lirc", 38, kTvbgExt868, 52},
  {"pace", "pace900", "KEY_POWER", "lirc", 38, kTvbgExt869, 25},
  {"pace", "xsat", "KEY_POWER", "lirc", 38, kTvbgExt870, 35},
  {"palcom", "Palcom_DSL-6_T", "KEY_POWER", "lirc", 38, kTvbgExt871, 67},
  {"panasonic", "DSS", "KEY_POWER", "lirc", 36, kTvbgExt872, 99},
  {"panasonic", "PANASONIC_TV", "KEY_POWER", "lirc", 38, kTvbgExt873, 47},
  {"panasonic", "Panasonic_EUR511224.TV", "KEY_POWER", "lirc", 38, kTvbgExt874, 99},
  {"panasonic", "Panasonic_EUR511224.VCR", "KEY_POWER", "lirc", 38, kTvbgExt875, 99},
  {"panasonic", "Panasonic_EUR511224.DVD", "KEY_POWER", "lirc", 38, kTvbgExt876, 99},
  {"panasonic", "EUR511515A.SAT", "KEY_POWER", "lirc", 38, kTvbgExt877, 99},
  {"panasonic", "EUR511515A.TV", "KEY_POWER", "lirc", 38, kTvbgExt878, 99},
  {"panasonic", "Panasonic_EUR571451", "KEY_POWER", "lirc", 38, kTvbgExt879, 99},
  {"panasonic", "Panasonic_EUR571465", "KEY_POWER", "lirc", 38, kTvbgExt880, 99},
  {"panasonic", "panasonic_tv_01", "POWER_OFF", "lirc", 38, kTvbgExt881, 99},
  {"panasonic", "panasonic_vcr1", "POWER_OFF", "lirc", 38, kTvbgExt882, 99},
  {"panasonic", "panasonic_vcr2", "KEY_POWER", "lirc", 38, kTvbgExt883, 99},
  {"panasonic", "panasonic_vcr2", "POWER_OFF", "lirc", 38, kTvbgExt884, 99},
  {"panasonic", "Panasonic_EUR7623X70", "KEY_POWER", "lirc", 38, kTvbgExt885, 99},
  {"panasonic", "EUR7628010", "KEY_POWER", "lirc", 38, kTvbgExt886, 99},
  {"panasonic", "EUR7628010_DVD", "KEY_POWER", "lirc", 38, kTvbgExt887, 99},
  {"panasonic", "Panasonic_EUR7662Y80", "KEY_POWER", "lirc", 38, kTvbgExt888, 99},
  {"panasonic", "Panasonic_EUR7702KF0", "KEY_POWER", "lirc", 38, kTvbgExt889, 99},
  {"panasonic", "Panasonic_EUR7914Z20", "KEY_POWER", "lirc", 38, kTvbgExt890, 115},
  {"panasonic", "Panasonic_N2QADC000006", "KEY_POWER", "lirc", 38, kTvbgExt891, 115},
  {"panasonic", "Panasonic_N2QAHB000022", "KEY_POWER", "lirc", 38, kTvbgExt892, 99},
  {"panasonic", "N2QAKB000001", "KEY_POWER", "lirc", 38, kTvbgExt893, 99},
  {"panasonic", "Panasonic_N2QAYB000010", "KEY_POWER", "lirc", 38, kTvbgExt894, 99},
  {"panasonic", "Panasonic_N2QAYB000128-DVD", "KEY_POWER", "lirc", 38, kTvbgExt895, 99},
  {"panasonic", "Panasonic_N2QAYB000128-TV", "KEY_POWER", "lirc", 38, kTvbgExt896, 99},
  {"panasonic", "Panasonic_N2QAYB000239", "KEY_POWER", "lirc", 38, kTvbgExt897, 99},
  {"panasonic", "Panasonic_N2QAYB000644-DVD", "KEY_POWER", "lirc", 38, kTvbgExt898, 99},
  {"panasonic", "vi", "KEY_POWER", "lirc", 36, kTvbgExt899, 99},
  {"panasonic", "Panasonic_VEQ0422", "KEY_POWER", "lirc", 38, kTvbgExt900, 47},
  {"panasonic", "Panasonic_VEQ1883", "KEY_POWER", "lirc", 36, kTvbgExt901, 99},
  {"panasonic", "VEQ2051", "KEY_POWER", "lirc", 38, kTvbgExt902, 99},
  {"panasonic", "Panasonic_VSQS0531", "KEY_POWER", "lirc", 38, kTvbgExt903, 47},
  {"panasonic", "Panasonic_VEQ0905", "KEY_POWER", "lirc", 38, kTvbgExt904, 47},
  {"panasonic", "Panasonic_VSQS1480", "KEY_POWER", "lirc", 38, kTvbgExt905, 21},
  {"pansat", "Pansat_2500a", "KEY_POWER", "lirc", 38, kTvbgExt906, 67},
  {"pansat", "Pansat_2700", "KEY_POWER", "lirc", 38, kTvbgExt907, 67},
  {"philips", "Philips_HTS3544", "KEY_POWER", "lirc", 36, kTvbgExt908, 44},
  {"philips", "Philips_PM335_0224", "KEY_POWER", "lirc", 38, kTvbgExt909, 31},
  {"philips", "Philips_PM335_0324", "KEY_POWER", "lirc", 38, kTvbgExt910, 51},
  {"philips", "Philips-PMDVD6T-Universal-AUX", "KEY_POWER", "lirc", 38, kTvbgExt911, 67},
  {"philips", "PHILIPS_RC2084401", "KEY_POWER", "lirc", 38, kTvbgExt912, 44},
  {"philips", "Philips_SBC_RU_510_U", "KEY_POWER", "lirc", 37, kTvbgExt913, 26},
  {"pioneer", "Pioneer_AXD-1531", "KEY_POWER", "lirc", 38, kTvbgExt914, 67},
  {"pioneer", "Pioneer_CU-VSX159", "KEY_POWER", "lirc", 39, kTvbgExt915, 67},
  {"pioneer", "Pioneer_CU-VSX159", "POWER_ON", "lirc", 39, kTvbgExt916, 67},
  {"q-sonic", "Q-Sonic", "KEY_POWER", "lirc", 38, kTvbgExt917, 25},
  {"rca", "RCA-F20507CP", "KEY_POWER", "lirc", 38, kTvbgExt918, 51},
  {"rca", "RCA_RCR311TCM1", "KEY_POWER", "lirc", 38, kTvbgExt919, 51},
  {"rca", "RCA_RCU600RS", "KEY_POWER", "lirc", 38, kTvbgExt920, 51},
  {"rca", "rca-tv03", "KEY_POWER", "lirc", 38, kTvbgExt921, 47},
  {"recor", "Philips_IRC-1304", "KEY_POWER", "lirc", 38, kTvbgExt922, 23},
  {"rolsen", "Rolsen_K10B-C1", "KEY_POWER", "lirc", 38, kTvbgExt923, 67},
  {"saba", "SabaTC460", "KEY_POWER", "lirc", 38, kTvbgExt924, 23},
  {"saba", "SabaTC545", "KEY_POWER", "lirc", 38, kTvbgExt925, 25},
  {"salora", "Salora_PayTV", "KEY_POWER", "lirc", 38, kTvbgExt926, 31},
  {"samsung", "Samsung_00021c", "KEY_POWER", "lirc", 38, kTvbgExt927, 67},
  {"samsung", "Samsung_00077A", "KEY_POWER", "lirc", 38, kTvbgExt928, 67},
  {"samsung", "Samsung_AA59-00316b", "KEY_POWER", "lirc", 38, kTvbgExt929, 67},
  {"samsung", "Samsung_AA59-00382A", "KEY_POWER", "lirc", 38, kTvbgExt930, 67},
  {"samsung", "Samsung_BN59-00516A_TV", "KEY_POWER", "lirc", 38, kTvbgExt931, 67},
  {"samsung", "Samsung_BN59-00516A_DVD", "KEY_POWER", "lirc", 38, kTvbgExt932, 87},
  {"samsung", "Samsung_BN59-00516A_STB", "KEY_POWER", "lirc", 38, kTvbgExt933, 67},
  {"samsung", "Samsung_BN59-00516A_CABLE", "KEY_POWER", "lirc", 38, kTvbgExt934, 67},
  {"samsung", "Samsung_BN59-00516A_VCR", "KEY_POWER", "lirc", 38, kTvbgExt935, 67},
  {"samsung", "Samsung-Dynaflat_TV", "KEY_POWER", "lirc", 38, kTvbgExt936, 67},
  {"samsung", "MF59", "KEY_POWER", "lirc", 38, kTvbgExt937, 67},
  {"samsung", "Samsung_SFT-702E", "KEY_POWER", "lirc", 38, kTvbgExt938, 67},
  {"samsung", "SAMSUNG_SAT_TM-59", "KEY_POWER", "lirc", 38, kTvbgExt939, 67},
  {"sanyo", "sanyoB13537", "KEY_POWER", "lirc", 38, kTvbgExt940, 67},
  {"sanyo", "B13540", "KEY_POWER", "lirc", 38, kTvbgExt941, 67},
  {"sanyo", "sanyo", "KEY_POWER", "lirc", 38, kTvbgExt942, 67},
  {"sanyo", "VCR", "KEY_POWER", "lirc", 38, kTvbgExt943, 67},
  {"sanyo", "sanyo-tv01", "KEY_POWER", "lirc", 38, kTvbgExt944, 67},
  {"schneider", "SCHNEIDER_RC206", "KEY_POWER", "lirc", 38, kTvbgExt945, 26},
  {"scientific_atlanta", "SA_3250", "POWER", "lirc", 58, kTvbgExt946, 47},
  {"scientific_atlanta", "Scientific-Altana_RM9834", "KEY_POWER", "lirc", 38, kTvbgExt947, 47},
  {"sezam", "SAT_SEZAM", "KEY_POWER", "lirc", 56, kTvbgExt948, 28},
  {"sharp", "sharp1781", "KEY_POWER", "lirc", 38, kTvbgExt949, 31},
  {"sharp", "Sharp_G0006AJ", "KEY_POWER", "lirc", 38, kTvbgExt950, 31},
  {"sharp", "G0247AJ", "KEY_POWER", "lirc", 38, kTvbgExt951, 31},
  {"sharp", "G1208AJ", "KEY_POWER", "lirc", 38, kTvbgExt952, 31},
  {"sharp", "Sharp_GA339WJSA", "KEY_POWER", "lirc", 38, kTvbgExt953, 31},
  {"sharp", "Sharp_GA538WJSA", "KEY_POWER", "lirc", 38, kTvbgExt954, 31},
  {"sherwood", "Sherwood-S2770R-CP-II", "KEY_POWER", "lirc", 38, kTvbgExt955, 67},
  {"siemens", "SIEMENS", "KEY_POWER", "lirc", 38, kTvbgExt956, 22},
  {"sky", "Sky_Navigator", "KEY_POWER", "lirc", 38, kTvbgExt957, 52},
  {"sky", "Sky_Navigator", "KEY_POWER", "lirc", 38, kTvbgExt958, 26},
  {"sony", "AMPIR", "KEY_POWER", "lirc", 40, kTvbgExt959, 28},
  {"sony", "Sony_KV-32LS35E", "KEY_POWER", "lirc", 38, kTvbgExt960, 26},
  {"sony", "SONY_RM-673", "KEY_POWER", "lirc", 38, kTvbgExt961, 25},
  {"sony", "tv", "KEY_POWER", "lirc", 38, kTvbgExt962, 25},
  {"sony", "sonytv", "KEY_POWER", "lirc", 38, kTvbgExt963, 25},
  {"sony", "RM-887", "KEY_POWER", "lirc", 38, kTvbgExt964, 25},
  {"sony", "AMP", "KEY_POWER", "lirc", 38, kTvbgExt965, 26},
  {"sony", "CD", "KEY_POWER", "lirc", 38, kTvbgExt966, 25},
  {"sony", "DECK_BA", "KEY_POWER", "lirc", 38, kTvbgExt967, 26},
  {"sony", "DSP", "KEY_POWER", "lirc", 38, kTvbgExt968, 41},
  {"sony", "DVD", "KEY_POWER", "lirc", 38, kTvbgExt969, 41},
  {"sony", "MDDAT", "KEY_POWER", "lirc", 38, kTvbgExt970, 25},
  {"sony", "SAT", "KEY_POWER", "lirc", 38, kTvbgExt971, 25},
  {"sony", "TUNER", "KEY_POWER", "lirc", 38, kTvbgExt972, 25},
  {"sony", "TV", "KEY_POWER", "lirc", 38, kTvbgExt973, 25},
  {"sony", "VCR1", "KEY_POWER", "lirc", 38, kTvbgExt974, 25},
  {"sony", "VCR2", "KEY_POWER", "lirc", 38, kTvbgExt975, 41},
  {"sony", "VCR3", "KEY_POWER", "lirc", 38, kTvbgExt976, 41},
  {"sony", "RM-ED006", "KEY_POWER", "lirc", 38, kTvbgExt977, 26},
  {"sony", "Sony_RM-ED009-12", "KEY_POWER", "lirc", 38, kTvbgExt978, 26},
  {"sony", "RM-ED019", "KEY_POWER", "lirc", 38, kTvbgExt979, 42},
  {"sony", "RM-U264", "KEY_POWER", "lirc", 38, kTvbgExt980, 26},
  {"sony", "RM-U305_func", "KEY_POWER", "lirc", 38, kTvbgExt981, 26},
  {"sony", "VCR", "KEY_POWER", "lirc", 38, kTvbgExt982, 67},
  {"sony", "RMV202_CBL013", "Power", "lirc", 38, kTvbgExt983, 67},
  {"sony", "RMV202_DVD001", "Power", "lirc", 38, kTvbgExt984, 42},
  {"sony", "RM-V302", "KEY_POWER", "lirc", 38, kTvbgExt985, 26},
  {"sony", "Sony_RM-V310-VCR", "KEY_POWER", "lirc", 38, kTvbgExt986, 26},
  {"sony", "RM-Y135", "KEY_POWER", "lirc", 38, kTvbgExt987, 25},
  {"sony", "RM-Y180", "KEY_POWER", "lirc", 38, kTvbgExt988, 25},
  {"sony", "RM-Y800", "KEY_POWER", "lirc", 40, kTvbgExt989, 32},
  {"sony", "RM-Y800", "POWER_OFF", "lirc", 40, kTvbgExt990, 32},
  {"sony", "RMT-136", "KEY_POWER", "lirc", 38, kTvbgExt991, 25},
  {"sony", "Sony_RMT-D142P", "KEY_POWER", "lirc", 38, kTvbgExt992, 41},
  {"sony", "Sony_RMT-D155A", "KEY_POWER", "lirc", 40, kTvbgExt993, 42},
  {"sony", "Sony_RMT-D173A", "KEY_POWER", "lirc", 38, kTvbgExt994, 42},
  {"sony", "SonyRMT-M12A", "KEY_POWER", "lirc", 38, kTvbgExt995, 25},
  {"sony", "Sony_RMT-M22", "KEY_POWER", "lirc", 38, kTvbgExt996, 26},
  {"sony", "TV", "POWER_OFF", "lirc", 40, kTvbgExt997, 26},
  {"sony", "TV", "KEY_POWER", "lirc", 40, kTvbgExt998, 26},
  {"sony", "Sony_RMT-V108-TV", "KEY_POWER", "lirc", 38, kTvbgExt999, 129},
  {"sony", "Sony_RMT-V108-VTR", "KEY_POWER", "lirc", 38, kTvbgExt1000, 129},
  {"sony", "Sony", "KEY_POWER", "lirc", 38, kTvbgExt1001, 25},
  {"sony", "Sony_RMT-V141K", "KEY_POWER", "lirc", 38, kTvbgExt1002, 25},
  {"sony", "Sony_RMT-V159J", "KEY_POWER", "lirc", 38, kTvbgExt1003, 26},
  {"sony", "Sony_RMT-V402A-VIDEO", "KEY_POWER", "lirc", 40, kTvbgExt1004, 26},
  {"sony", "Sony_RMT-V501A", "KEY_POWER", "lirc", 38, kTvbgExt1005, 42},
  {"sony", "Sony_RMT-V501E", "KEY_POWER", "lirc", 38, kTvbgExt1006, 42},
  {"sony", "Sony_RMT-VB201U", "KEY_POWER", "lirc", 40, kTvbgExt1007, 42},
  {"starhub", "starhub", "KEY_POWER", "lirc", 38, kTvbgExt1008, 67},
  {"strong", "strong_srt8540", "KEY_POWER", "lirc", 38, kTvbgExt1009, 67},
  {"strong", "STRONG", "KEY_POWER", "lirc", 38, kTvbgExt1010, 67},
  {"supportplus", "AMP", "Power", "lirc", 38, kTvbgExt1011, 67},
  {"teac", "HD-15-TV_DMP", "KEY_POWER", "lirc", 38, kTvbgExt1012, 129},
  {"technics", "amplifier", "KEY_POWER", "lirc", 38, kTvbgExt1013, 99},
  {"teco", "Teco_TZRM67G", "KEY_POWER", "lirc", 38, kTvbgExt1014, 51},
  {"telefunken", "FB1320", "KEY_POWER", "lirc", 38, kTvbgExt1015, 25},
  {"telefunken", "Telefunken_RC1132", "KEY_POWER", "lirc", 38, kTvbgExt1016, 23},
  {"telefunken", "TV-RC_1127", "KEY_POWER", "lirc", 38, kTvbgExt1017, 23},
  {"telefunken", "Telefunken_TV", "KEY_POWER", "lirc", 38, kTvbgExt1018, 23},
  {"telefunken", "TELEFUNKEN_TVRC-1345_TOP", "KEY_POWER", "lirc", 38, kTvbgExt1019, 23},
  {"terratec", "Terratec_Cinergy_C_PCI_HD", "KEY_POWER", "lirc", 38, kTvbgExt1020, 67},
  {"terratec", "Terratec_Cinergy_DT_USB_XS_Diversity", "KEY_POWER", "lirc", 38, kTvbgExt1021, 67},
  {"terratec", "terratec_cinergy", "KEY_POWER", "lirc", 38, kTvbgExt1022, 67},
  {"teufel", "DS5", "KEY_POWER", "lirc", 38, kTvbgExt1023, 67},
  {"teufel", "Teufel-IP42RC", "KEY_POWER", "lirc", 38, kTvbgExt1024, 67},
  {"tevion", "Tevion_DFA_2005", "KEY_POWER", "lirc", 38, kTvbgExt1025, 67},
  {"tevion", "Tevion", "power", "lirc", 38, kTvbgExt1026, 67},
  {"tevion", "cd", "power", "lirc", 38, kTvbgExt1027, 31},
  {"tevion", "Tevion_TDR51DV", "KEY_POWER", "lirc", 38, kTvbgExt1028, 67},
  {"thomson", "Thomson_RC8003N", "KEY_POWER", "lirc", 38, kTvbgExt1029, 25},
  {"thomson", "Thomson_RCT_311_SE1G", "KEY_POWER", "lirc", 38, kTvbgExt1030, 25},
  {"thomson", "THOMSON_ROC85_DVD", "Power", "lirc", 38, kTvbgExt1031, 25},
  {"thomson", "THOMSON_ROC85_CAB", "Power", "lirc", 38, kTvbgExt1032, 51},
  {"thomson", "THOMSON_ROC85_AUX", "Power", "lirc", 38, kTvbgExt1033, 87},
  {"thomson", "TV", "KEY_POWER", "lirc", 38, kTvbgExt1034, 23},
  {"topfield", "Topfield_PVR_5000", "KEY_POWER", "lirc", 38, kTvbgExt1035, 67},
  {"topfield", "TF4000Fi", "KEY_POWER", "lirc", 38, kTvbgExt1036, 67},
  {"topfield", "Topfield_TP-014", "KEY_POWER", "lirc", 38, kTvbgExt1037, 67},
  {"toshiba", "CT-832", "KEY_POWER", "lirc", 38, kTvbgExt1038, 67},
  {"toshiba", "Toshiba_CT-859", "KEY_POWER", "lirc", 38, kTvbgExt1039, 67},
  {"toshiba", "Toshiba_CT-90101_DVD", "KEY_POWER", "lirc", 38, kTvbgExt1040, 67},
  {"toshiba", "Toshiba_CT-90287-REGZA-LINK", "KEY_POWER", "lirc", 38, kTvbgExt1041, 67},
  {"toshiba", "TOSHTV", "KEY_POWER", "lirc", 40, kTvbgExt1042, 67},
  {"toshiba", "Toshiba_DC-SBH2", "KEY_POWER", "lirc", 38, kTvbgExt1043, 67},
  {"toshiba", "Toshiba_RM-614Q", "KEY_POWER", "lirc", 38, kTvbgExt1044, 67},
  {"toshiba", "toshiba", "KEY_POWER", "lirc", 38, kTvbgExt1045, 67},
  {"toshiba", "VC-642T", "KEY_POWER", "lirc", 40, kTvbgExt1046, 67},
  {"toshiba", "toshiba-vcr", "KEY_POWER", "lirc", 38, kTvbgExt1047, 129},
  {"toshiba", "toshiba-vcr", "KEY_POWER", "lirc", 38, kTvbgExt1048, 67},
  {"toshiba", "VCR-2230", "KEY_POWER", "lirc", 38, kTvbgExt1049, 67},
  {"total_media_in_hand", "Total_Media_In_Hand_DVB-T", "KEY_POWER", "lirc", 38, kTvbgExt1050, 67},
  {"ultrawave", "Ultrawave_3500PFTA", "KEY_POWER", "lirc", 38, kTvbgExt1051, 67},
  {"universal", "conrad_vcr_sony_030", "KEY_POWER", "lirc", 38, kTvbgExt1052, 21},
  {"universal", "CV250", "KEY_POWER", "lirc", 38, kTvbgExt1053, 67},
  {"universal", "uni77", "KEY_POWER", "lirc", 38, kTvbgExt1054, 47},
  {"universal", "TCM64745", "KEY_POWER", "lirc", 38, kTvbgExt1055, 47},
  {"viewsat", "Viewsat_SAT", "KEY_POWER", "lirc", 38, kTvbgExt1056, 67},
  {"viewsonic", "Viewsonic_N3200w", "KEY_POWER", "lirc", 38, kTvbgExt1057, 51},
  {"wd", "WD_HDTVMediaPlayerV1", "KEY_POWER", "lirc", 38, kTvbgExt1058, 67},
  {"wd", "WDTVLive", "KEY_POWER", "lirc", 38, kTvbgExt1059, 67},
  {"wd", "WD_TV_LIVE_REMOTE", "KEY_POWER", "lirc", 38, kTvbgExt1060, 67},
  {"yamaha", "DSP-A970", "KEY_POWER", "lirc", 38, kTvbgExt1061, 67},
  {"yamaha", "YAMAHA_RAV-12", "KEY_POWER", "lirc", 38, kTvbgExt1062, 67},
  {"yamaha", "YAMAHA-RAV294", "KEY_POWER", "lirc", 38, kTvbgExt1063, 67},
  {"yamaha", "receiver", "KEY_POWER", "lirc", 38, kTvbgExt1064, 67},
  {"yamaha", "yamaha-amp", "KEY_POWER", "lirc", 38, kTvbgExt1065, 67},
  {"yamaha", "VP37310", "KEY_POWER", "lirc", 38, kTvbgExt1066, 67},
  {"zalman", "Zalman_HD160XT", "KEY_POWER", "lirc", 38, kTvbgExt1067, 67},
  {"zenith", "zenith", "KEY_POWER", "lirc", 42, kTvbgExt1068, 33},
  {"zenith", "ZENITH_VCR", "KEY_POWER", "lirc", 38, kTvbgExt1069, 43},
  {"zenith", "ZENITH_VCR", "KEY_POWER", "lirc", 38, kTvbgExt1070, 25},
  {"zenith", "Zenith_ZN5015_CODE838", "KEY_POWER", "lirc", 38, kTvbgExt1071, 42},
  {"Philips", "47PFG4109/77", "on", "smartir", 38, kTvbgExt1072, 39},
  {"Philips", "47PFG4109/77", "off", "smartir", 38, kTvbgExt1073, 41},
  {"Philips", "32PFS6908/12, Philips 32PFS6908/12", "on", "smartir", 38, kTvbgExt1074, 319},
  {"Sony", "KDL-46HX800", "on", "smartir", 38, kTvbgExt1075, 207},
  {"LG", "22MT47DC", "on", "smartir", 38, kTvbgExt1076, 83},
  {"LG", "LH6235D", "on", "smartir", 38, kTvbgExt1077, 139},
  {"LG", "43UM7510PSB, OLED55B8SSC", "on", "smartir", 38, kTvbgExt1078, 71},
  {"LG", "32LC2R", "on", "smartir", 38, kTvbgExt1079, 99},
  {"Samsung", "UE40F6500, UE40H7000SL", "on", "smartir", 38, kTvbgExt1080, 67},
  {"Samsung", "UE40F6500, UE40H7000SL", "off", "smartir", 38, kTvbgExt1081, 67},
  {"Samsung", "UE40C6000, UE40D6500, UE32H5500, UE22D5000", "on", "smartir", 38, kTvbgExt1082, 135},
  {"Samsung", "UN55JU7500", "on", "smartir", 38, kTvbgExt1083, 67},
  {"Samsung", "UN55JU7500", "off", "smartir", 38, kTvbgExt1084, 67},
  {"Samsung", "QE49Q7FAM", "on", "smartir", 38, kTvbgExt1085, 203},
  {"Samsung", "QE49Q7FAM", "off", "smartir", 38, kTvbgExt1086, 67},
  {"Samsung", "QE65Q67RAUXRU", "on", "smartir", 38, kTvbgExt1087, 277},
  {"Samsung", "QE65Q67RAUXRU", "off", "smartir", 38, kTvbgExt1088, 273},
  {"Insignia", "NS-42D510NA15", "on", "smartir", 38, kTvbgExt1089, 71},
  {"Insignia", "NS-42D510NA15", "off", "smartir", 38, kTvbgExt1090, 67},
  {"Toshiba", "42C3530D", "on", "smartir", 38, kTvbgExt1091, 71},
  {"Yamaha", "Unknown", "on", "smartir", 38, kTvbgExt1092, 71},
  {"Yamaha", "Unknown", "off", "smartir", 38, kTvbgExt1093, 75},
  {"Yamaha", "VR50590", "on", "smartir", 38, kTvbgExt1094, 67},
  {"Yamaha", "AS201", "on", "smartir", 38, kTvbgExt1095, 75},
  {"Yamaha", "YAS-109", "on", "smartir", 38, kTvbgExt1096, 71},
  {"Yamaha", "YAS-109", "off", "smartir", 38, kTvbgExt1097, 71},
  {"Logitech", "Z906", "on", "smartir", 38, kTvbgExt1098, 75},
  {"Logitech", "Z-5500", "on", "smartir", 38, kTvbgExt1099, 75},
  {"Logitech", "Z-5450", "on", "smartir", 38, kTvbgExt1100, 71},
  {"TCL", "55EP640", "on", "smartir", 38, kTvbgExt1101, 155},
  {"TCL", "55EP640", "off", "smartir", 38, kTvbgExt1102, 51},
  {"Pace", "TDS850NNZ, TDC850NF", "on", "smartir", 38, kTvbgExt1103, 71},
  {"Silver", "MEO", "on", "smartir", 38, kTvbgExt1104, 83},
  {"Silver", "MEO", "off", "smartir", 38, kTvbgExt1105, 83},
  {"TurboX", "TXV-2420", "on", "smartir", 38, kTvbgExt1106, 131},
  {"Thomson", "40FA3203", "on", "smartir", 38, kTvbgExt1107, 155},
  {"Thomson", "40FA3203", "off", "smartir", 38, kTvbgExt1108, 155},
  {"Grunding", "GSB-810", "on", "smartir", 38, kTvbgExt1109, 135},
  {"Sky", "SkyQ black, SkyQ mini", "on", "smartir", 38, kTvbgExt1110, 59},
  {"Bauhn", "Aldi", "on", "smartir", 38, kTvbgExt1111, 135},
  {"OPTOMA", "HD27", "on", "smartir", 38, kTvbgExt1112, 71},
  {"Xiaomi", "MiBox, MItv", "on", "smartir", 38, kTvbgExt1113, 47},
  {"Pioneer", "X-CM56", "on", "smartir", 38, kTvbgExt1114, 475},
  {"JBL", "Cinema SB160", "on", "smartir", 38, kTvbgExt1115, 71},
  {"JBL", "jblbar20aioblkep", "on", "smartir", 38, kTvbgExt1116, 71},
  {"JBL", "jblbar20aioblkep", "off", "smartir", 38, kTvbgExt1117, 75},
  {"Andersson", "L4223FDC PVR", "on", "smartir", 38, kTvbgExt1118, 43},
  {"Edifier", "R1280DB", "on", "smartir", 38, kTvbgExt1119, 71},
  {"Edifier", "R2000DB", "on", "smartir", 38, kTvbgExt1120, 75},
  {"Kanto", "YU6", "on", "smartir", 38, kTvbgExt1121, 71},
  {"Onkyo", "TX-SR508, TX-SR700", "on", "smartir", 38, kTvbgExt1122, 71},
  {"Onkyo", "TX-SR508, TX-SR700", "off", "smartir", 38, kTvbgExt1123, 71},
  {"JVC", "RX-5022R", "on", "smartir", 38, kTvbgExt1124, 69},
  {"Epson", "MG-850HD", "on", "smartir", 38, kTvbgExt1125, 135},
  {"Dialog", "J-103BF", "on", "smartir", 38, kTvbgExt1126, 67},
  {"Dialog", "J-103BF", "off", "smartir", 38, kTvbgExt1127, 67},
  {"Kivi", "40F600GU", "on", "smartir", 38, kTvbgExt1128, 71},
  {"Kivi", "40F600GU", "off", "smartir", 38, kTvbgExt1129, 71},
  {"Sharp", "LC-32LE700E, LC-32LE700S, LC-40LE700E, LC-40LE700S, LC-46LE700E, LC-46LE700S, LC-52LE700E, LC-52LE700S, LC-32LX700E, LC-", "on", "smartir", 38, kTvbgExt1130, 95},
  {"Denon", "AVR-X2200W, RC-1192", "on", "smartir", 38, kTvbgExt1131, 199},
  {"Denon", "AVR-X2200W, RC-1192", "off", "smartir", 38, kTvbgExt1132, 199},
  {"Cambridge Audio", "AXR100", "on", "smartir", 38, kTvbgExt1133, 75},
  {"BIONAIRE", "BT91R", "POWER", "irplus", 38, kTvbgExt1134, 23},
  {"DotStone", "PIP 4 Port HDMI Switcher", "POWER", "irplus", 38, kTvbgExt1135, 67},
  {"LG", "AKB74915318 Full-function Remote", "POWER", "irplus", 38, kTvbgExt1136, 67},
};
static const uint16_t kTvbgExtendedRawCount = sizeof(kTvbgExtendedRaw) / sizeof(kTvbgExtendedRaw[0]);

// ================= Part 5: extended parsed power codes =================
static const TvbgParsed kTvbgExtendedParsed[] = {
  {"unknown", "SIRC", 0x00000001u, 0x00000014u},
  {"unknown", "NEC", 0x00000001u, 0x00000003u},
  {"unknown", "NEC", 0x00000003u, 0x0000001Du},
  {"unknown", "NECext", 0x0000A0BAu, 0x0000B34Cu},
  {"unknown", "SIRC", 0x00000010u, 0x00000015u},
  {"unknown", "NECext", 0x0000DF00u, 0x0000001Cu},
  {"unknown", "NECext", 0x00004931u, 0x00000063u},
  {"unknown", "NECext", 0x00001818u, 0x000000C0u},
  {"unknown", "NECext", 0x00006F80u, 0x0000000Au},
  {"unknown", "NEC", 0x00000048u, 0x00000000u},
  {"unknown", "NECext", 0x00007B80u, 0x00000013u},
  {"unknown", "NECext", 0x00007E80u, 0x00000018u},
  {"unknown", "NEC", 0x00000050u, 0x00000008u},
  {"unknown", "NECext", 0x00007580u, 0x0000000Au},
  {"unknown", "NECext", 0x00005780u, 0x0000000Au},
  {"unknown", "NECext", 0x00004685u, 0x00000012u},
  {"unknown", "NECext", 0x0000AD50u, 0x00000000u},
  {"unknown", "NECext", 0x0000AD50u, 0x00000002u},
  {"unknown", "NECext", 0x00005583u, 0x000000C2u},
  {"unknown", "NECext", 0x0000BD00u, 0x00000001u},
  {"unknown", "Samsung32", 0x00000000u, 0x0000000Fu},
  {"unknown", "Samsung32", 0x00000016u, 0x0000000Fu},
  {"unknown", "NECext", 0x00006880u, 0x00000049u},
  {"unknown", "NECext", 0x00000286u, 0x00000049u},
  {"unknown", "Samsung32", 0x00000017u, 0x00000014u},
  {"unknown", "NEC", 0x00000000u, 0x00000033u},
  {"unknown", "NEC", 0x00000028u, 0x00000010u},
};
static const uint16_t kTvbgExtendedParsedCount = sizeof(kTvbgExtendedParsed) / sizeof(kTvbgExtendedParsed[0]);

// Total sweep entries: 466 (Parts 1-3) + 1137 (Part 4) + 27 (Part 5) = 1630.

#endif // TVBGONE_ALL_IN_ONE_H
