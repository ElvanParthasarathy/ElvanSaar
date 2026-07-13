#include <windows.h>
#include <shlobj.h>
#include <stdio.h>

int main() {
    char p[MAX_PATH];
    HRESULT hr = SHGetFolderPathA(NULL, CSIDL_LOCAL_APPDATA, NULL, 0, p);
    printf("Result: %ld\nPath: %s\n", hr, p);
    return 0;
}
