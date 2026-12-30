// Static addresses differ between the original and updated 32-bit games.
// Select the image once. Each subsystem checks its own code sites before use.
#ifndef RCX_LAYOUT_H
#define RCX_LAYOUT_H
#include <windows.h>
#include <stdint.h>
#include <string.h>

static inline BOOL rcxClassic(void){
#ifdef RCX_TEST_CLASSIC
    return RCX_TEST_CLASSIC;
#else
    static int original=-1;
    if(original<0){
        const BYTE *exe=(const BYTE*)GetModuleHandleW(NULL);
        original=FALSE;
        if((uintptr_t)exe==0x400000){
            const IMAGE_NT_HEADERS *pe=(const IMAGE_NT_HEADERS*)(exe+((const IMAGE_DOS_HEADER*)exe)->e_lfanew);
            // Both the 29- and 30-car rosters add a 24 KiB data section.
            original=(pe->OptionalHeader.SizeOfImage==0x2a5000 || pe->OptionalHeader.SizeOfImage==0x2ab000) &&
                !memcmp(exe+0xa73e4,"scottish2",10) &&
                !memcmp(exe+0x9569e,"CreateRally8@4",14);
        }
    }
    return original;
#endif
}
#define RCX_ADDR(updated,retail) (rcxClassic()?(retail):(updated))
#endif
