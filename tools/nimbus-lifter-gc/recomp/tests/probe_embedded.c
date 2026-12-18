// Copyright (c) 2026 The Nimbus Project. All rights reserved.
/* Optional test oracle bridge. Link only in external test scratch, never in a core. */
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
extern bool embedded_data_word(int mode, uint32_t word);
int main(void) {
    const uint32_t samples[] = {0, 1, 2, 31, 32, 127, 128, 255, 256, 65535, 65536,
        0x01010101u, 0x02020202u, 0x03030303u, 0x04040404u, 0x20202020u,
        0x41414141u, 0x7E7E7E7Eu, 0x7F7F7F7Fu, 0xFFFFFFFFu, 0x80000000u};
    for (int mode = 0; mode < 3; ++mode) {
        for (unsigned i = 0; i < sizeof(samples)/sizeof(samples[0]); ++i)
            printf("mode=%d word=%08X data=%d\n", mode, samples[i], (int)embedded_data_word(mode, samples[i]));
        for (unsigned lane = 0; lane < 4; ++lane) {
            printf("mode=%d lane=%u allowed=", mode, lane);
            for (unsigned value = 0; value < 256; ++value)
                if (embedded_data_word(mode, value << (lane*8))) printf("%02X,", value);
            puts("");
        }
    }
    return 0;
}
