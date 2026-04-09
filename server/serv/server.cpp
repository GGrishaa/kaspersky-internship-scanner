#include <winsock2.h>
#include <windows.h>
#include <ws2tcpip.h>

#include <fstream>
#include <iostream>
#include <map>
#include <mutex>
#include <string>
#include <vector>


struct ChildInfo {
  HANDLE hProcess;
  HANDLE hRead;
};

struct stats {
  int checkedFiles = 0;
  std::map<std::string, int> patternsCounter;
};

stats stat;
std::mutex statsMutex;
std::vector<ChildInfo> children;
bool running = true;
SOCKET listenSock = INVALID_SOCKET;
HANDLE hNamedPipeThread = NULL;
bool namedPipeRunning = true;
std::mutex childrenMutex;

BOOL WINAPI consoleHandler(DWORD signal) {
  if (signal == CTRL_C_EVENT || signal == CTRL_BREAK_EVENT) {
    running = false;
    if (listenSock != INVALID_SOCKET) {
      closesocket(listenSock);
      listenSock = INVALID_SOCKET;
    }
    return TRUE;
  }
  return FALSE;
}

void readStatsFromPipe(HANDLE hRead) {
  int count = 0;
  DWORD bytesRead;
  if (!ReadFile(hRead, &count, sizeof(count), &bytesRead, NULL) ||
      bytesRead != sizeof(count))
    return;

  std::lock_guard<std::mutex> lock(statsMutex);
  stat.checkedFiles++;
  for (int i = 0; i < count; ++i) {
    int len = 0;
    if (!ReadFile(hRead, &len, sizeof(len), &bytesRead, NULL) ||
        bytesRead != sizeof(len))
      break;
    std::string pat(len, '\0');
    if (!ReadFile(hRead, &pat[0], len, &bytesRead, NULL) ||
        bytesRead != static_cast<DWORD>(len))
      break;
    stat.patternsCounter[pat]++;
  }
}

void collectFinishedChildren() {
  std::lock_guard<std::mutex> lock(childrenMutex);
  for (auto it = children.begin(); it != children.end();) {
    DWORD exitCode;
    if (GetExitCodeProcess(it->hProcess, &exitCode) &&
        exitCode != STILL_ACTIVE) {
      readStatsFromPipe(it->hRead);
      CloseHandle(it->hProcess);
      CloseHandle(it->hRead);
      it = children.erase(it);
    } else {
      ++it;
    }
  }
}

DWORD WINAPI namedPipeThread(LPVOID) {
  HANDLE hPipe =
      CreateNamedPipe("\\\\.\\pipe\\stats", PIPE_ACCESS_DUPLEX,
                      PIPE_TYPE_BYTE | PIPE_READMODE_BYTE | PIPE_WAIT,
                      PIPE_UNLIMITED_INSTANCES, 4096, 4096, 0, NULL);
  if (hPipe == INVALID_HANDLE_VALUE) {
    std::cerr << "Named pipe creation failed" << std::endl;
    return 1;
  }

  while (namedPipeRunning) {
    BOOL connected = ConnectNamedPipe(hPipe, NULL);
    if (!connected && GetLastError() != ERROR_PIPE_CONNECTED) break;

    char request = 0;
    DWORD bytesRead;
    if (ReadFile(hPipe, &request, 1, &bytesRead, NULL) && bytesRead == 1 &&
        request == 'S') {
      collectFinishedChildren();

      std::lock_guard<std::mutex> lock(statsMutex);
      std::string response =
          "Checked files: " + std::to_string(stat.checkedFiles) + "\n";
      for (const auto& [pat, cnt] : stat.patternsCounter) {
        response += pat + ": " + std::to_string(cnt) + "\n";
      }
      DWORD bytesWritten;
      WriteFile(hPipe, response.c_str(), response.size(), &bytesWritten, NULL);
    }

    FlushFileBuffers(hPipe);
    DisconnectNamedPipe(hPipe);
  }
  CloseHandle(hPipe);
  return 0;
}

int main(int argc, char* argv[]) {
  if (argc != 3) {
    std::cerr << "Error usage: server.exe <configFile> <port>" << std::endl;
    return 1;
  }
  std::string configFile = argv[1];
  int port = std::stoi(argv[2]);

  WSADATA WSAData;
  if (WSAStartup(MAKEWORD(2, 2), &WSAData) != 0) {
    std::cerr << "WSAStartup failed" << std::endl;
    return 1;
  }

  SetConsoleCtrlHandler(consoleHandler, TRUE);

  listenSock = socket(AF_INET, SOCK_STREAM, 0);
  if (listenSock == INVALID_SOCKET) {
    std::cerr << "Socket creation failed" << std::endl;
    return 1;
  }

  sockaddr_in serverAddr;
  serverAddr.sin_family = AF_INET;
  serverAddr.sin_addr.s_addr = INADDR_ANY;
  serverAddr.sin_port = htons(port);

  if (bind(listenSock, (sockaddr*)&serverAddr, sizeof(serverAddr)) ==
      SOCKET_ERROR) {
    std::cerr << "Bind failed" << std::endl;
    closesocket(listenSock);
    WSACleanup();
    return 1;
  }

  if (listen(listenSock, SOMAXCONN) == SOCKET_ERROR) {
    std::cerr << "Listen failed" << std::endl;
    closesocket(listenSock);
    WSACleanup();
    return 1;
  }

  hNamedPipeThread = CreateThread(NULL, 0, namedPipeThread, NULL, 0, NULL);
  if (hNamedPipeThread == NULL) {
    std::cerr << "Failed to create named pipe thread" << std::endl;
  }

  std::cout << "Server waits!" << std::endl;

  while (running) {
    collectFinishedChildren();

    SOCKET clientSock = accept(listenSock, nullptr, nullptr);
    if (clientSock == INVALID_SOCKET) {
      if (!running) break;
      std::cerr << "Accept failed" << std::endl;
      continue;
    }

    HANDLE hRead, hWrite;
    if (!CreatePipe(&hRead, &hWrite, NULL, 0)) {
      std::cerr << "CreatePipe failed" << std::endl;
      closesocket(clientSock);
      continue;
    }
    SetHandleInformation(hWrite, HANDLE_FLAG_INHERIT, HANDLE_FLAG_INHERIT);
    SetHandleInformation((HANDLE)clientSock, HANDLE_FLAG_INHERIT,
                         HANDLE_FLAG_INHERIT);

    std::string args = "child.exe " + std::to_string((uintptr_t)clientSock) +
                       " " + configFile + " " +
                       std::to_string((uintptr_t)hWrite);

    STARTUPINFOA si = {sizeof(si)};
    PROCESS_INFORMATION pi;
    if (!CreateProcessA(NULL, (LPSTR)args.c_str(), NULL, NULL, TRUE, 0, NULL,
                        NULL, &si, &pi)) {
      std::cerr << "CreateProcess failed" << std::endl;
      closesocket(clientSock);
      CloseHandle(hRead);
      CloseHandle(hWrite);
      continue;
    }

    CloseHandle(hWrite);
    closesocket(clientSock);

    {
      std::lock_guard<std::mutex> lock(childrenMutex);
      children.push_back({pi.hProcess, hRead});
    }
    CloseHandle(pi.hThread);
  }

  namedPipeRunning = false;
  HANDLE hTemp = CreateFile("\\\\.\\pipe\\stats", GENERIC_READ | GENERIC_WRITE,
                            0, NULL, OPEN_EXISTING, 0, NULL);
  if (hTemp != INVALID_HANDLE_VALUE) {
    char dummy = 'Q';
    DWORD written;
    WriteFile(hTemp, &dummy, 1, &written, NULL);
    CloseHandle(hTemp);
  }
  if (hNamedPipeThread != NULL) {
    WaitForSingleObject(hNamedPipeThread, 5000);
    CloseHandle(hNamedPipeThread);
  }

  for (auto& child : children) {
    WaitForSingleObject(child.hProcess, INFINITE);
    readStatsFromPipe(child.hRead);
    CloseHandle(child.hProcess);
    CloseHandle(child.hRead);
  }
  children.clear();

  closesocket(listenSock);
  WSACleanup();
  return 0;
}