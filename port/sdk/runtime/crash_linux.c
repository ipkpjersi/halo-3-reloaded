// port/sdk/runtime (Linux host): reports for headless runs, as on Windows. Resolve the addresses with the link map
// (BUILD_DIR/stage1/halo3.map); the stage-1 build keeps frame pointers.
//   poison    a fault on a poisoned datum (stub_report.c) is reported by name, not as a crash;
//   crash     on SIGSEGV, SIGBUS, SIGILL or SIGFPE, prints the signal, the faulting address and the return addresses
//             along the frame-pointer chain, then exits with 6 or hands the fault back to Android;
//   watchdog  PORT_WATCHDOG=SECONDS: after that long, samples the main thread five times, 200 ms apart, then exits
//             with 8.
#define _GNU_SOURCE
#include "port_runtime.h"
#include "diagnostics.h"
#include "diagnostic_elf.h"

#include <link.h>
#include <pthread.h>
#include <signal.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/uio.h>
#include <ucontext.h>
#include <unistd.h>

// One bounded report per invocation. Logcat otherwise splits every fragment
// into a separate record. Build the message on the stack without locks or TLS.
typedef struct port_crash_report {
    char text[2048];
    size_t used;
} port_crash_report;

static void port_append(port_crash_report *report, const char *text)
{
    while (*text && report->used < sizeof(report->text) - 1)
        report->text[report->used++] = *text++;
    report->text[report->used] = 0;
}

static void port_write_hex(port_crash_report *report, unsigned long value)
{
    char text[2 * sizeof(value) + 3] = "0x";
    for (int i = (int)sizeof(text) - 2; i >= 2; i--, value >>= 4)
        text[i] = "0123456789abcdef"[value & 15];
    port_append(report, text);
}

// Record the executable range at startup. Never take the loader lock in a signal handler.
static unsigned long port_image_base, port_code_begin, port_code_end;
#if defined(PORT_GAME_DIAGNOSTICS)
static unsigned port_build_prefix;

// Some ELF notes are present only in the file. Only read notes covered by a
// readable load segment of the main executable, before installing the handlers.
static unsigned port_find_build_prefix(const struct dl_phdr_info *info)
{
    for (unsigned i = 0; i < info->dlpi_phnum; ++i) {
        const ElfW(Phdr) *note = &info->dlpi_phdr[i];
        if (note->p_type != PT_NOTE || note->p_align != 4)
            continue;
        for (unsigned j = 0; j < info->dlpi_phnum; ++j) {
            const ElfW(Phdr) *load = &info->dlpi_phdr[j];
            if (load->p_type != PT_LOAD || !(load->p_flags & PF_R) || note->p_vaddr < load->p_vaddr ||
                note->p_filesz > load->p_filesz || note->p_vaddr - load->p_vaddr > load->p_filesz - note->p_filesz)
                continue;
            unsigned id = port_elf_build_prefix((const unsigned char *)(info->dlpi_addr + note->p_vaddr), note->p_filesz);
            if (id) return id;
        }
    }
    return 0;
}
#endif

static int port_find_code(struct dl_phdr_info *info, size_t size, void *unused)
{
    (void)size;
    (void)unused;
#ifdef __ANDROID__
    if (!port_android_game_module(info))
#else
    if (info->dlpi_name && info->dlpi_name[0])
#endif
        return 0;
#if defined(PORT_GAME_DIAGNOSTICS)
    port_build_prefix = port_find_build_prefix(info);
#endif
    for (unsigned i = 0; i < info->dlpi_phnum; ++i) {
        const ElfW(Phdr) *segment = &info->dlpi_phdr[i];
        if (segment->p_type == PT_LOAD && segment->p_offset == 0)
            port_image_base = info->dlpi_addr + segment->p_vaddr;
        if (segment->p_type == PT_LOAD && (segment->p_flags & PF_X)) {
            port_code_begin = info->dlpi_addr + segment->p_vaddr;
            port_code_end = port_code_begin + segment->p_memsz;
            break;
        }
    }
    return 1;
}

// A page can be mapped but unreadable (e.g. a stack guard). Let the kernel
// copy what it can without risking a second fault inside the signal handler.
static size_t port_read_words(const unsigned long *address, unsigned long *words, size_t count)
{
    struct iovec local = {words, count * sizeof(*words)}, remote = {(void *)address, local.iov_len};
    ssize_t bytes = process_vm_readv(getpid(), &local, 1, &remote, 1, 0);
    return bytes > 0 ? (size_t)bytes / sizeof(*words) : 0;
}

// A bad return can destroy the frame chain. Report possible callers separately
// from confirmed frames, without dumping the rest of the thread's stack.
static void port_write_stack(port_crash_report *report, const unsigned long *stack)
{
    unsigned long words[512];
    size_t count = port_read_words(stack, words, sizeof(words) / sizeof(*words));
    port_append(report, "port: stack:");
    for (size_t i = 0; i < count && i < 16; ++i) {
        port_append(report, " ");
        port_write_hex(report, words[i]);
    }
    port_append(report, count ? "\n" : " unavailable\n");
    unsigned found = 0;
    for (size_t i = 0; i < count && found < 16; ++i) {
        if (words[i] < port_code_begin || words[i] >= port_code_end)
            continue;
        port_diag_stack((unsigned)(words[i] - port_image_base));
        port_append(report, found++ ? " " : "port: possible game callers: ");
        port_write_hex(report, words[i]);
    }
    if (found)
        port_append(report, "\n");
}

static void port_write_frames(port_crash_report *report, unsigned long eip, unsigned long ebp)
{
    port_append(report, "port: at ");
    port_write_hex(report, eip);
    port_append(report, ", frames:");
    unsigned long frame[2];
    for (int depth = 0; depth < 24 && ebp && !(ebp & 3) &&
         port_read_words((const unsigned long *)ebp, frame, 2) == 2; ++depth) {
        port_append(report, " ");
        port_write_hex(report, frame[1]);
        if (frame[1] >= port_code_begin && frame[1] < port_code_end)
            port_diag_stack((unsigned)(frame[1] - port_image_base));
        if (frame[0] <= ebp)
            break;
        ebp = frame[0];
    }
    port_append(report, "\n");
}

#ifdef __aarch64__
#define PORT_IP(uc) ((uc)->uc_mcontext.pc)
#define PORT_BP(uc) ((uc)->uc_mcontext.regs[29])
#define PORT_SP(uc) ((uc)->uc_mcontext.sp)
#else
#ifdef __x86_64__
#define PORT_REG_IP REG_RIP
#define PORT_REG_BP REG_RBP
#define PORT_REG_SP REG_RSP
#else
#define PORT_REG_IP REG_EIP
#define PORT_REG_BP REG_EBP
#define PORT_REG_SP REG_ESP
#endif
#define PORT_IP(uc) ((uc)->uc_mcontext.gregs[PORT_REG_IP])
#define PORT_BP(uc) ((uc)->uc_mcontext.gregs[PORT_REG_BP])
#define PORT_SP(uc) ((uc)->uc_mcontext.gregs[PORT_REG_SP])
#endif

static pthread_t port_main_thread;
#ifdef __ANDROID__
static struct sigaction port_saved_actions[NSIG];
#endif

static void port_crash_handler(int signal_number, siginfo_t *info, void *context)
{
    if (signal_number == SIGSEGV && port_poisoned_access(info->si_addr))
        return; // the datum is accessible now: the access runs again
    const ucontext_t *uc = (const ucontext_t *)context;
#if defined(PORT_GAME_DIAGNOSTICS)
    const unsigned long pc = (unsigned long)PORT_IP(uc);
    port_diag_fault(PD_STATE_FAULT, (unsigned)signal_number,
        pc >= port_code_begin && pc < port_code_end ? (unsigned)(pc - port_image_base) : 0, port_build_prefix);
#endif
    port_crash_report report = {0};
    port_append(&report, "port: signal ");
    port_append(&report, signal_number == SIGSEGV ? "SIGSEGV" : signal_number == SIGBUS ? "SIGBUS"
                     : signal_number == SIGILL ? "SIGILL" : "SIGFPE");
    port_append(&report, " at address ");
    port_write_hex(&report, (unsigned long)info->si_addr);
    port_append(&report, "\nport: image base ");
    port_write_hex(&report, port_image_base);
    port_append(&report, "\n");
    port_append(&report, pthread_equal(pthread_self(), port_main_thread) ? "port: main thread\n" : "port: worker thread\n");
    port_write_frames(&report, (unsigned long)PORT_IP(uc), (unsigned long)PORT_BP(uc));
    // the words at the stack pointer: a call through a bad pointer leaves its caller's return address on top, where
    // the frame chain (EBP/RBP) has nothing to show
    port_write_stack(&report, (const unsigned long *)PORT_SP(uc));
    port_write_error(report.text);
#ifdef __ANDROID__
    // Restore Android's native crash handler so debuggerd can capture the
    // original fault context. A synchronous fault repeats on return. Signals
    // explicitly sent by a process have to be requeued.
    if (sigaction(signal_number, &port_saved_actions[signal_number], NULL) == 0 &&
        (info->si_code > 0 || raise(signal_number) == 0))
        return;
    _exit(6);
#else
    port_exit(6);
#endif
}

// The watchdog interrupts the main thread with SIGPROF; the handler prints where it is.
static unsigned int port_watchdog_seconds;

static void port_sample_handler(int signal_number, siginfo_t *info, void *context)
{
    (void)signal_number; (void)info;
    const ucontext_t *uc = (const ucontext_t *)context;
    port_crash_report report = {0};
    port_write_frames(&report, (unsigned long)PORT_IP(uc), (unsigned long)PORT_BP(uc));
    port_write_error(report.text);
}

static void *port_watchdog(void *parameter)
{
    (void)parameter;
    sleep(port_watchdog_seconds);
    port_diag_fault(PD_STATE_WATCHDOG, 8, 0, port_build_prefix);
    port_write_error("port: watchdog: main thread samples\n");
    for (int sample = 0; sample < 5; sample++) {
        pthread_kill(port_main_thread, SIGPROF);
        usleep(200000);
    }
    port_exit(8);
    return 0;
}

static void port_on_signal(int signal_number, void (*handler)(int, siginfo_t *, void *))
{
    struct sigaction action;
    memset(&action, 0, sizeof(action));
    action.sa_sigaction = handler;
    action.sa_flags = SA_SIGINFO | SA_ONSTACK | SA_RESTART;
    sigemptyset(&action.sa_mask);
#ifdef __ANDROID__
    sigaction(signal_number, &action, &port_saved_actions[signal_number]);
#else
    sigaction(signal_number, &action, 0);
#endif
}

void port_install_crash_handler(void)
{
    port_main_thread = pthread_self();
    dl_iterate_phdr(port_find_code, 0);
    // An alternate signal stack, so a stack overflow is reported too.
    static unsigned char alternate_stack[64 * 1024];
    stack_t stack = {alternate_stack, 0, sizeof(alternate_stack)};
    sigaltstack(&stack, 0);
    port_on_signal(SIGSEGV, port_crash_handler);
    port_on_signal(SIGBUS, port_crash_handler);
    port_on_signal(SIGILL, port_crash_handler);
    port_on_signal(SIGFPE, port_crash_handler);
    const char *seconds = getenv("PORT_WATCHDOG");
    if (seconds == 0 || atoi(seconds) <= 0)
        return;
    port_watchdog_seconds = (unsigned int)atoi(seconds);
    port_on_signal(SIGPROF, port_sample_handler);
    pthread_t watchdog;
    pthread_create(&watchdog, 0, port_watchdog, 0);
}

void port_set_page_access(void *address, unsigned long size, int accessible)
{
    port_set_page_protection(address, size, accessible ? PORT_ACCESS_READ_WRITE : PORT_ACCESS_NONE);
}

void port_set_page_protection(void *address, unsigned long size, int access)
{
    // mprotect takes whole pages: round the range out.
    const unsigned long mask = (unsigned long)getpagesize() - 1;
    unsigned long first = (unsigned long)address & ~mask;
    unsigned long end = ((unsigned long)address + size + mask) & ~mask;
    int protect = access == PORT_ACCESS_NONE ? PROT_NONE : access == PORT_ACCESS_READ ? PROT_READ : PROT_READ | PROT_WRITE;
    mprotect((void *)first, end - first, protect);
}
