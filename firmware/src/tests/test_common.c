//Shared helpers for the hardware test programs

//include other files
#include <stdio.h>
#include "pico/stdlib.h"
#include "tests.h"

#if LIB_PICO_STDIO_USB
#include "pico/stdio_usb.h"
#endif

#define MONITOR_WAIT_MS   15000   // how long to wait for a serial monitor before starting anyway

//printf goes over the board's own USB port. Anything printed before a serial monitor
//is open is lost, so give the person up to 15 s to open one (pio device monitor).
void tests_wait_for_monitor(void)
{
#if LIB_PICO_STDIO_USB
    absolute_time_t give_up = make_timeout_time_ms(MONITOR_WAIT_MS);

    while (!stdio_usb_connected() && !time_reached(give_up))
    {
        sleep_ms(50);
    }

    sleep_ms(500);   // let the monitor finish opening
#else
    sleep_ms(2000);
#endif
}
