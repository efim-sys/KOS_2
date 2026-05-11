#include <stdint.h>

int unpack_poctech(uint8_t *d) {
    return (d[5]<<8 | d[6])*100/673;
}