#include <winsock2.h>
#include <windows.h>

#include <iostream>
#include <string>
#include <vector>

#include "common.h"

#define MAX_BUF_LEN 4096

int main(int argc, char* argv[]) {
  if (argc != 4) {
    std::cerr
        << "Error usage: child.exe <socketHandle> <configFile> <pipeHandle>"
        << std::endl;
    return 1;
  }

  SOCKET clientSock = (SOCKET)(uintptr_t)std::stoull(argv[1]);
  std::string configFile = argv[2];
  HANDLE hPipe = (HANDLE)(uintptr_t)std::stoull(argv[3]);

  WSADATA wsaData;
  if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0) {
    std::cerr << "WSAStartup failed in child" << std::endl;
    return 1;
  }

  auto patterns = loadPatterns(configFile);

  std::string content;
  char buf[MAX_BUF_LEN];
  int bytesRead;
  while ((bytesRead = recv(clientSock, buf, sizeof(buf), 0)) > 0)
    content.append(buf, bytesRead);
  if (bytesRead == SOCKET_ERROR) {
    std::cerr << "Error receiving data from client" << std::endl;
    closesocket(clientSock);
    WSACleanup();
    CloseHandle(hPipe);
    return 1;
  }

  auto found = findMalwarePatterns(content, patterns);
  char response = found.empty() ? '0' : '1';
  send(clientSock, &response, 1, 0);

  int count = static_cast<int>(found.size());
  DWORD bytesWritten;
  WriteFile(hPipe, &count, sizeof(count), &bytesWritten, NULL);
  for (const auto& pat : found) {
    int len = static_cast<int>(pat.size());
    WriteFile(hPipe, &len, sizeof(len), &bytesWritten, NULL);
    WriteFile(hPipe, pat.c_str(), len, &bytesWritten, NULL);
  }

  CloseHandle(hPipe);
  closesocket(clientSock);
  WSACleanup();
  return 0;
}