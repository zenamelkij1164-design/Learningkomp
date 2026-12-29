#include "ChatCommon.h"

#include <iostream>
#include <thread>
#include <mutex>
#include <vector>
#include <algorithm>

using namespace std;

struct ClientInfo {
    SOCKET socket;
    string nickname;
};

vector<ClientInfo> clients;
mutex clientsMutex;

void sendToAll(PACKET type, const string& message, SOCKET exceptSocket = INVALID_SOCKET) {
    lock_guard<mutex> lock(clientsMutex);

    for (const auto& client : clients) {
        if (client.socket != exceptSocket) {
            sendPacket(client.socket, type, message);
        }
    }
}

bool nicknameIsTaken(const string& nickname) {
    for (const auto& client : clients) {
        if (client.nickname == nickname) return true;
    }
    return false;
}

void clientThread(SOCKET clientSocket) {
    string nickname;
    bool registered = false;

    // Первый пакет от клиента обязательно содержит ник.
    while (true) {
        PACKET type;
        string payload;

        if (!recvPacket(clientSocket, type, payload)) {
            closesocket(clientSocket);
            return;
        }

        if (type != PACKET::NICK) {
            sendPacket(clientSocket, PACKET::ERROR_MSG, "Сначала необходимо указать ник.");
            continue;
        }

        nickname = payload;

        if (nickname.empty() || nickname.size() > 24 ||
            nickname.find('\0') != string::npos) {
            sendPacket(clientSocket, PACKET::ERROR_MSG,
                "Ник должен содержать от 1 до 24 символов.");
            continue;
        }

        {
            lock_guard<mutex> lock(clientsMutex);
            if (nicknameIsTaken(nickname)) {
                sendPacket(clientSocket, PACKET::NICK_TAKEN, "Этот ник уже занят.");
                continue;
            }

            clients.push_back({ clientSocket, nickname });
            registered = true;
        }

        sendPacket(clientSocket, PACKET::NICK_OK, "Добро пожаловать, " + nickname + "!");
        sendToAll(PACKET::JOIN, nickname, clientSocket);
        cout << "[+] Подключился: " << nickname << endl;
        break;
    }

    while (true) {
        PACKET type;
        string payload;

        if (!recvPacket(clientSocket, type, payload)) break;

        if (type == PACKET::PUBLIC_MSG) {
            // Сервер сам добавляет ник отправителя.
            sendToAll(PACKET::PUBLIC_MSG, joinFields(nickname, payload));
        }
        else if (type == PACKET::PRIVATE_MSG) {
            string targetNickname, message;
            splitFields(payload, targetNickname, message);

            bool delivered = false;
            {
                lock_guard<mutex> lock(clientsMutex);
                for (const auto& client : clients) {
                    if (client.nickname == targetNickname) {
                        delivered = sendPacket(client.socket, PACKET::PRIVATE_MSG,
                            joinFields(nickname, targetNickname, message));
                        break;
                    }
                }
            }

            if (!delivered) {
                sendPacket(clientSocket, PACKET::ERROR_MSG,
                    "Пользователь '" + targetNickname + "' не найден или недоступен.");
            }
        }
        else if (type == PACKET::DISCONNECT) {
            break;
        }
    }

    if (registered) {
        {
            lock_guard<mutex> lock(clientsMutex);
            clients.erase(remove_if(clients.begin(), clients.end(),
                [clientSocket](const ClientInfo& c) {
                    return c.socket == clientSocket;
                }), clients.end());
        }

        sendToAll(PACKET::LEAVE, nickname);
        cout << "[-] Отключился: " << nickname << endl;
    }

    shutdown(clientSocket, SD_BOTH);
    closesocket(clientSocket);
}

int main() {
    setlocale(LC_ALL, "Russian");

    WSADATA wsaData;
    int result = WSAStartup(MAKEWORD(2, 2), &wsaData);
    if (result != 0) {
        cerr << "Ошибка WSAStartup: " << result << endl;
        return 1;
    }

    SOCKET listenSocket = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (listenSocket == INVALID_SOCKET) {
        cerr << "Не удалось создать сокет." << endl;
        WSACleanup();
        return 1;
    }

    sockaddr_in serverAddress{};
    serverAddress.sin_family = AF_INET;
    serverAddress.sin_port = htons(CHAT_PORT);
    serverAddress.sin_addr.s_addr = htonl(INADDR_ANY);

    if (bind(listenSocket, reinterpret_cast<sockaddr*>(&serverAddress),
        sizeof(serverAddress)) == SOCKET_ERROR) {
        cerr << "Ошибка bind. Возможно, порт " << CHAT_PORT << " уже занят." << endl;
        closesocket(listenSocket);
        WSACleanup();
        return 1;
    }

    if (listen(listenSocket, SOMAXCONN) == SOCKET_ERROR) {
        cerr << "Ошибка listen." << endl;
        closesocket(listenSocket);
        WSACleanup();
        return 1;
    }

    cout << "Сервер чата запущен. Порт: " << CHAT_PORT << endl;
    cout << "Ожидание подключений..." << endl;

    while (true) {
        SOCKET clientSocket = accept(listenSocket, nullptr, nullptr);
        if (clientSocket == INVALID_SOCKET) {
            cerr << "Ошибка accept." << endl;
            continue;
        }

        thread(clientThread, clientSocket).detach();
    }

    closesocket(listenSocket);
    WSACleanup();
    return 0;
}
