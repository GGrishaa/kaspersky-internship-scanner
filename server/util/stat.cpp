#include <windows.h>

#include <iostream>
#include <string>

#define MAX_BUF_LEN 4096

int main() {
  HANDLE hPipe = CreateFile("\\\\.\\pipe\\stats", GENERIC_READ | GENERIC_WRITE,
                            0, NULL, OPEN_EXISTING, 0, NULL);
  if (hPipe == INVALID_HANDLE_VALUE) {
    std::cerr << "Error connecting server" << std::endl;
    return 1;
  }

  char request = 'S';
  DWORD bytesWritten;
  if (!WriteFile(hPipe, &request, 1, &bytesWritten, NULL) ||
      bytesWritten != 1) {
    std::cerr << "Failed to send request to server" << std::endl;
    CloseHandle(hPipe);
    return 1;
  }

  std::string stat;
  char buf[MAX_BUF_LEN];
  DWORD bytesRead;
  while (ReadFile(hPipe, buf, sizeof(buf), &bytesRead, NULL) && bytesRead != 0)
    stat.append(buf, bytesRead);

  std::cout << stat;
  CloseHandle(hPipe);
  return 0;
}