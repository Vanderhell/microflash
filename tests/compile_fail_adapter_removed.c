#include "mflash.h"

int main(void)
{
    mflash_conf_io_t io;
    (void)io;
    return (int)mflash_make_conf_io(NULL, 0U, NULL);
}
