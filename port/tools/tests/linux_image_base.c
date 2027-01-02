// Check the loader snapshot and formatter without installing a signal handler or causing a fault.
#include "../../sdk/runtime/crash_linux.c"
#include <assert.h>
#include <dlfcn.h>

int main(void)
{
    Dl_info loaded;
    assert(dladdr((void *)&main, &loaded));
    assert(dl_iterate_phdr(port_find_code, 0) == 1);
    assert(port_image_base == (unsigned long)loaded.dli_fbase);
    assert(port_code_begin <= (unsigned long)&main && (unsigned long)&main < port_code_end);

    port_crash_report report = {0};
    port_write_hex(&report, 0x123456789abcdef0ul);
    assert(!strcmp(report.text, "0x123456789abcdef0"));
    port_append(&report, " ");
    port_write_hex(&report, 1);
    assert(!strcmp(report.text, "0x123456789abcdef0 0x0000000000000001"));
    assert(report.used == strlen(report.text));
    return 0;
}
