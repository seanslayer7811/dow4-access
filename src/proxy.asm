; Every VERSION.dll function goes on to the one in System32. The real addresses are in realFns, filled in DllMain
; (proxy.cpp) before anything can call them.
EXTERN realFns:QWORD
.code
PROXY MACRO name, index
PUBLIC P_&name
P_&name PROC
    jmp QWORD PTR [realFns + index * 8]
P_&name ENDP
ENDM
PROXY GetFileVersionInfoA, 0
PROXY GetFileVersionInfoByHandle, 1
PROXY GetFileVersionInfoExA, 2
PROXY GetFileVersionInfoExW, 3
PROXY GetFileVersionInfoSizeA, 4
PROXY GetFileVersionInfoSizeExA, 5
PROXY GetFileVersionInfoSizeExW, 6
PROXY GetFileVersionInfoSizeW, 7
PROXY GetFileVersionInfoW, 8
PROXY VerFindFileA, 9
PROXY VerFindFileW, 10
PROXY VerInstallFileA, 11
PROXY VerInstallFileW, 12
PROXY VerLanguageNameA, 13
PROXY VerLanguageNameW, 14
PROXY VerQueryValueA, 15
PROXY VerQueryValueW, 16
END
