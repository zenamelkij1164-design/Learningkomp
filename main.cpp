#define _WINSOCK_DEPRECATED_NO_WARNINGS
#include <iostream>
#include <string>
#include <sstream>
#include <vector>
#include <winsock2.h>
#include <ws2tcpip.h>

#pragma comment(lib, "Ws2_32.lib")
using namespace std;

const int SERVER_PORT = 8080;

bool initWinsock() {
    WSADATA wsaData;
    return WSAStartup(MAKEWORD(2, 2), &wsaData) == 0;
}

void runHttpServer() {
    SOCKET listenSocket = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (listenSocket == INVALID_SOCKET) {
        cerr << "socket() error: " << WSAGetLastError() << endl;
        return;
    }

    sockaddr_in serverAddress{};
    serverAddress.sin_family = AF_INET;
    serverAddress.sin_port = htons(SERVER_PORT);
    serverAddress.sin_addr.s_addr = INADDR_ANY;

    if (bind(listenSocket, reinterpret_cast<sockaddr*>(&serverAddress),
             sizeof(serverAddress)) == SOCKET_ERROR) {
        cerr << "bind() error: " << WSAGetLastError() << endl;
        closesocket(listenSocket);
        return;
    }

    if (listen(listenSocket, SOMAXCONN) == SOCKET_ERROR) {
        cerr << "listen() error: " << WSAGetLastError() << endl;
        closesocket(listenSocket);
        return;
    }

    cout << "HTTP-server started: http://127.0.0.1:" << SERVER_PORT << "/" << endl;
    cout << "Stop server with Ctrl+C." << endl;

    while (true) {
        sockaddr_in clientAddress{};
        int clientSize = sizeof(clientAddress);
        SOCKET clientSocket = accept(listenSocket,
            reinterpret_cast<sockaddr*>(&clientAddress), &clientSize);

        if (clientSocket == INVALID_SOCKET) {
            cerr << "accept() error: " << WSAGetLastError() << endl;
            continue;
        }

        char buffer[8192]{};
        int received = recv(clientSocket, buffer, sizeof(buffer) - 1, 0);
        if (received > 0) {
            string request(buffer, received);
            cout << "\n----- HTTP request received -----\n" << request
                 << "\n---------------------------------\n";

            istringstream requestStream(request);
            string method, path, version;
            requestStream >> method >> path >> version;

            string status = "200 OK";
            string contentType = "text/html; charset=utf-8";
            string body;

            if (method != "GET") {
                status = "405 Method Not Allowed";
                body = "<html><body><h1>405 Method Not Allowed</h1></body></html>";
            } else if (path == "/" || path == "/index.html") {
                body =
                    "<!DOCTYPE html><html lang='ru'><head><meta charset='UTF-8'>"
                    "<title>HTTP server C++</title></head><body>"
                    "<h1>HTTP-сервер на C++ работает!</h1>"
                    "<p>Страница получена браузером по протоколу HTTP поверх TCP.</p>"
                    "<p><a href='/health'>Проверить состояние сервера</a></p>"
                    "</body></html>";
            } else if (path == "/health") {
                contentType = "text/plain; charset=utf-8";
                body = "OK: HTTP server is running.";
            } else {
                status = "404 Not Found";
                body = "<html><body><h1>404 Not Found</h1></body></html>";
            }

            ostringstream response;
            response << "HTTP/1.1 " << status << "\r\n"
                     << "Content-Type: " << contentType << "\r\n"
                     << "Content-Length: " << body.size() << "\r\n"
                     << "Connection: close\r\n"
                     << "Server: SimpleCppHttpServer/1.0\r\n\r\n"
                     << body;

            string responseText = response.str();
            send(clientSocket, responseText.c_str(),
                 static_cast<int>(responseText.size()), 0);
            cout << "Response sent: " << status << endl;
        }
        closesocket(clientSocket);
    }

    closesocket(listenSocket);
}

void runHttpClient() {
    const char* host = "neverssl.com";
    const char* port = "80";

    addrinfo hints{};
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_protocol = IPPROTO_TCP;

    addrinfo* result = nullptr;
    int rc = getaddrinfo(host, port, &hints, &result);
    if (rc != 0) {
        cerr << "getaddrinfo() error: " << rc << endl;
        return;
    }

    SOCKET clientSocket = INVALID_SOCKET;
    for (addrinfo* ptr = result; ptr != nullptr; ptr = ptr->ai_next) {
        clientSocket = socket(ptr->ai_family, ptr->ai_socktype, ptr->ai_protocol);
        if (clientSocket == INVALID_SOCKET) continue;
        if (connect(clientSocket, ptr->ai_addr, static_cast<int>(ptr->ai_addrlen)) == 0)
            break;
        closesocket(clientSocket);
        clientSocket = INVALID_SOCKET;
    }
    freeaddrinfo(result);

    if (clientSocket == INVALID_SOCKET) {
        cerr << "Could not connect to " << host << ":" << port << endl;
        return;
    }

    string request = "GET / HTTP/1.1\r\n"
                     "Host: neverssl.com\r\n"
                     "User-Agent: CppTcpHttpClient/1.0\r\n"
                     "Connection: close\r\n\r\n";

    cout << "Sending request:\n" << request << endl;
    int sent = send(clientSocket, request.c_str(), static_cast<int>(request.size()), 0);
    if (sent == SOCKET_ERROR) {
        cerr << "send() error: " << WSAGetLastError() << endl;
        closesocket(clientSocket);
        return;
    }

    cout << "----- Server response -----\n";
    char buffer[4096];
    int received;
    while ((received = recv(clientSocket, buffer, sizeof(buffer), 0)) > 0)
        cout.write(buffer, received);
    if (received == SOCKET_ERROR)
        cerr << "\nrecv() error: " << WSAGetLastError() << endl;
    cout << "\n----- End of response -----\n";
    closesocket(clientSocket);
}

int main() {
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);

    if (!initWinsock()) {
        cerr << "WSAStartup() failed." << endl;
        return 1;
    }

    cout << "PROJECT 3 - HTTP over TCP sockets\n"
         << "1 - Start HTTP server (port 8080)\n"
         << "2 - Run HTTP client (GET neverssl.com:80)\n"
         << "Choose: ";
    int choice;
    cin >> choice;

    if (choice == 1) runHttpServer();
    else if (choice == 2) runHttpClient();
    else cout << "Unknown option." << endl;

    WSACleanup();
    return 0;
}
