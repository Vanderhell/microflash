#include "mflash.h"

extern const char *microflash_multi_tu_a(void);
extern const char *microflash_multi_tu_b(void);

int main(void)
{
    return (microflash_multi_tu_a() != NULL && microflash_multi_tu_b() != NULL) ? 0 : 1;
}
