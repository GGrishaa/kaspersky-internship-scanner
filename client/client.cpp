#include <winsock2.h>
#include <ws2tcpip.h>

#include <fstream>
#include <iostream>
#include <string>

int main(int argc, char* argv[]) {
  if (argc != 3) {
    std::cerr << "Error Usage: client.exe <testFile> <port>" << std::endl;
    return 1;
  }

  std::string testFile = argv[1];
  int port = std::stoi(argv[2]);

  std::ifstream file(testFile, std::ios::binary);
  if (!file.is_open()) {
    std::cerr << "Error opening file for check: " << testFile << std::endl;
    return 1;
  }

  std::string content((std::istreambuf_iterator<char>(file)),
                      std::istreambuf_iterator<char>());
  file.close();

  WSADATA wsaData;
  if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0) {
    std::cerr << "WSAStartup failed" << std::endl;
    return 1;
  }

  SOCKET sock = socket(AF_INET, SOCK_STREAM, 0);
  if (sock == INVALID_SOCKET) {
    std::cerr << "Socket creation failed" << std::endl;
    WSACleanup();
    return 1;
  }

  sockaddr_in serverAddr;
  serverAddr.sin_family = AF_INET;
  serverAddr.sin_port = htons(port);
  inet_pton(AF_INET, "127.0.0.1", &serverAddr.sin_addr);

  if (connect(sock, (sockaddr*)&serverAddr, sizeof(serverAddr)) ==
      SOCKET_ERROR) {
    std::cerr << "Socket connect failed" << std::endl;
    closesocket(sock);
    WSACleanup();
    return 1;
  }

  if (send(sock, content.c_str(), content.size(), 0) == SOCKET_ERROR) {
    std::cerr << "Send socket failed" << std::endl;
    closesocket(sock);
    WSACleanup();
    return 1;
  }
  shutdown(sock, SD_SEND);
  char result;
  if (recv(sock, &result, 1, 0) != 1) {
    std::cerr << "Error getting answer from server" << std::endl;
    closesocket(sock);
    WSACleanup();
    return 1;
  }

  std::cout << (result == '0' ? "Alright :)" : "Infected :(") << std::endl;
  closesocket(sock);
  WSACleanup();
  return 0;
}