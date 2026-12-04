#ifndef TESTS_H
#define TESTS_H

//Hardware test programs. Each one is picked by a PlatformIO environment
//(see platformio.ini) and never returns.
void test_sd_run(void);        // pio run -e test_sd -t upload
void test_display_run(void);   // pio run -e test_display -t upload
void test_input_run(void);     // pio run -e test_input -t upload

#endif
