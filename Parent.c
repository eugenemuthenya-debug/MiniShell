#include <stdio.h>
#include <windows.h>
//This are our headers

int main(void) {
    //our command we want to run and it takes abt 30sec
    
    char cmd [] = "ping -n 30 127.0.0.1";
    //two blank window structs:

    STARTUPINFOA si; //how windows will set up the new child window/handles(unique tag/id)
    PROCESS_INFORMATION pi; //windows will write back the new child's PID and handles.
    ZeroMemory(&si, sizeof(si)); //ZeroMemory: wipes out any random garbage data in memory
    si.cb = sizeof(si); //tells windows size of struct
    ZeroMemory(&pi, sizeof(pi));

    if (!CreateProcessA(NULL, cmd, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi)) {
        printf("Failed to start ping (error %lu)\n", GetLastError());
        return 1;
        //asks windows to launch ping.exe as a child process of parent.exe
    }
    printf("parent.exe (PID %lu) started ping.exe (PID %lu) and is exiting now.\n",
    GetCurrentProcessId(),pi.dwProcessId);

    //CLose our handles and exit immediately while ping keeps running
    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);
    return 0;
}