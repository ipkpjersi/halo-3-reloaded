#pragma once

#if !defined(_XBOX) || defined(__clang__)
// True only when the Disc 2 menu was actually selected by the storage layer.
extern "C" int __cdecl port_mythic_menu_active(void);
#endif
