
#include "syscall.h"
#include "vga_driver.h"
#include "loader.h"
#include "user_lib.h"


static uint64_t SysExit(
    uint64_t exit_code,
    uint64_t a2,
    uint64_t a3,
    uint64_t a4,
    uint64_t a5
) {
    (void)a2;
    (void)a3;
    (void)a4;
    (void)a5;

    LoaderAbortActiveGame(LOADER_RESULT_OK, (int)exit_code);
    
    return 0;
}


void UserLibInit(void) {

}