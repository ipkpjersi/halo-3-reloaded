"""CPU checks of the menu storage and the offline owner's and shared content enumeration."""
from pathlib import Path
import subprocess
import tempfile

root = Path(__file__).resolve().parents[3]
online = (root / "port/sdk/online/xlive_offline.cpp").read_text(encoding="utf-8")
# Run the production enumerator up to its trace output, with a counted listing in place of disk I/O.
start = online.index("port_content_package g_content_scratch[")
enumerate_content = online[start:online.index("    if (trace_on())", start)] + "    return result;\n}\n"

fixture = r"""
#include <assert.h>
#include <stdlib.h>
#include <string.h>
#define PORT_MS_ABI
#include "port/sdk/kernel/content.h"
#define HALO3_64BIT 1
#define CSERIES_CRT_XDK_H
static bool expanded, out_of_memory;
static void *GetProcessHeap() { return nullptr; }
static void *RtlAllocateHeap(void *, int, size_t bytes) { return out_of_memory ? nullptr : malloc(bytes); }
static void RtlFreeHeap(void *, int, void *p) { free(p); }
#include "saved_games/saved_item_list.h"
extern "C" int __cdecl port_config_expanded_saves() { return expanded; }

static int live;
struct row {
    row() { ++live; }
    ~row() { --live; }
    long index;
};
static void menu(long extra) {
    SAVED_ITEM_LIST(row, rows);
    assert(rows.initialize(extra));
    long capacity = SAVED_ITEM_LIST_CAPACITY(rows);
    assert(capacity == (expanded ? 2048 + extra : 151) && live == capacity);
    for (long i = 0; i < capacity; ++i) rows[i].index = i - extra;
    if (expanded) assert(rows[capacity - 1].index == 2047);
}

using DWORD = unsigned int;
using BYTE = unsigned char;
enum { ERROR_SUCCESS = 0, ERROR_NO_MORE_FILES = 18, ERROR_INSUFFICIENT_BUFFER = 122,
       XCONTENT_MAX_DISPLAYNAME_LENGTH = PORT_CONTENT_DISPLAY_NAME, k_title_id = 1,
       k_content_shared_owner = 0, k_xcontentflag_enum_excludecommon = 1 };
struct XCONTENT_DATA {
    DWORD DeviceID, dwContentType;
    unsigned short szDisplayName[PORT_CONTENT_DISPLAY_NAME];
    char szFileName[PORT_CONTENT_FILE_NAME];
};
struct s_enumeration {
    DWORD owner, items_per_call, flags, content_type, position;
};
static DWORD own, shared, scans[2];
extern "C" unsigned int port_content_list(unsigned long long owner, DWORD, DWORD, DWORD first,
    port_content_package *items, DWORD want, DWORD *got, DWORD *total)
{
    ++scans[owner];
    *total = owner ? own : shared;
    *got = 0;
    for (DWORD i = first; i < *total && *got < want; ++i) {
        auto &item = items[(*got)++];
        item.display_name[0] = (unsigned short)(i + (owner ? 0 : own));
        item.file_name[0] = owner ? 'p' : 's';
    }
    return 0;
}
""" + enumerate_content + r"""
static XCONTENT_DATA page[2048];
static void read_page(s_enumeration &e, DWORD size, DWORD expected, DWORD profiles, DWORD common) {
    DWORD first = e.position, count;
    scans[0] = scans[1] = 0;
    DWORD result = enumerate_content(&e, (BYTE *)page, size * sizeof(page[0]), &count);
    assert(result == (expected ? ERROR_SUCCESS : ERROR_NO_MORE_FILES));
    assert(scans[1] == profiles && scans[0] == common);
    assert(count == expected && e.position == first + expected);
    for (DWORD i = 0; i < count; ++i) {
        assert(page[i].szDisplayName[0] == first + i);
        assert(page[i].szFileName[0] == (first + i < own ? 'p' : 's'));
    }
}

int main() {
    menu(1);
    expanded = true;
    menu(0); menu(1); menu(23);
    assert(!live);
    out_of_memory = true;
    SAVED_ITEM_LIST(row, empty);
    assert(!empty.initialize(1) && !empty.capacity() && !live);

    s_enumeration e = {1, 2048, 0, 1, 0};
    own = 2048;
    read_page(e, 2048, 2048, 1, 0);
    own = 1500; shared = 548; e.position = 0;
    read_page(e, 2048, 2048, 1, 1);
    e.position = 1498;
    read_page(e, 4, 4, 1, 1);
    read_page(e, 2048, 546, 1, 1);
    read_page(e, 2048, 0, 1, 1);
    e.flags = k_xcontentflag_enum_excludecommon; e.position = 1498;
    read_page(e, 4, 2, 1, 0);
    read_page(e, 4, 0, 1, 0);
    own = 0; e.owner = k_content_shared_owner; e.flags = 0; e.position = 0;
    read_page(e, 2048, 548, 0, 1);
}
"""

with tempfile.TemporaryDirectory() as folder:
    program = Path(folder) / "saved_catalogue.cpp"
    program.write_text(fixture, encoding="utf-8")
    exe = program.with_suffix(".exe")
    subprocess.run(["clang++", "-std=c++17", "-fms-extensions", "-Wall", "-Wextra", "-Werror",
                    "-I", root, "-I", root / "include", program, "-o", exe], check=True)
    subprocess.run([exe], check=True)
print("Passed saved item limits, menu storage, single-pass listings and shared content paging")
