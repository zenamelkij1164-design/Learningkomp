#include "ChatCommon.h"

#include <iostream>
#include <thread>
#include <atomic>
#include <limits>

using namespace std;

atomic<bool> connected(true);
SOCKET serverSocket = INVALID_SOCKET;

void receiveMessages() {
    while (connected) {
        PACKET type;
        string payload;

        if (!recvPacket(serverSocket, type, payload)) {
            connected = false;
            cout << "\nСоединение с сервером потеряно." << endl;
            break;
        }

        string first, second, third;

        switch (type) {
        case PACKET::NICK_OK:
            cout << "[СЕРВЕР] " << payload << endl;
            break;

        case PACKET::NICK_TAKEN:
            cout << "[ОШИБКА] " << payload << endl;
            break;

        case PACKET::JOIN:
            cout << "\n*** Пользователь " << payload << " вошёл в чат ***" << endl;
            break;

        case PACKET::LEAVE:
            cout << "\n*** Пользователь " << payload << " покинул чат ***" << endl;
            break;

        case PACKET::PUBLIC_MSG:
            splitFields(payload, first, second);
            cout << "\n[" << first << "]: " << second << endl;
            break;

        case PACKET::PRIVATE_MSG:
            splitFields(payload, first, second, third);
            cout << "\n[ЛИЧНОЕ от " << first << "]: " << third << endl;
            break;

        case PACKET::ERROR_MSG:
            cout << "\n[ОШИБКА] " << payload << endl;
            break;

        default:
            break;
        }

        cout << "> " << flush;
    }
}

int main() {
    setlocale(LC_ALL, "Russian");

    WSADATA wsaData;
    int result = WSAStartup(MAKEWORD(2, 2), &wsaData);
    if (result != 0) {
        cerr << "Ошибка WSAStartup: " << result << endl;
        return 1;
    }

    serverSocket = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (serverSocket == INVALID_SOCKET) {
        cerr << "Не удалось создать сокет." << endl;
        WSACleanup();
        return 1;
    }

    sockaddr_in serverAddress{};
    serverAddress.sin_family = AF_INET;
    serverAddress.sin_port = htons(CHAT_PORT);

    // Для запуска сервера и клиента на одном компьютере.
    // Для подключения по сети замени адрес на IPv4 компьютера-сервера.
    inet_pton(AF_INET, "127.0.0.1", &serverAddress.sin_addr);

    if (connect(serverSocket, reinterpret_cast<sockaddr*>(&serverAddress),
        sizeof(serverAddress)) == SOCKET_ERROR) {
        cerr << "Не удалось подключиться. Сначала запусти сервер." << endl;
        closesocket(serverSocket);
        WSACleanup();
        return 1;
    }

    string nickname;
    bool nicknameAccepted = false;

    // Регистрируем ник до запуска отдельного потока приёма сообщений.
    while (!nicknameAccepted) {
        cout << "Введите ваш ник (1-24 символа): ";
        if (!getline(cin, nickname) || nickname.empty() || nickname.size() > 24) {
            cout << "Некорректный ник. Попробуйте ещё раз." << endl;
            continue;
        }

        if (!sendPacket(serverSocket, PACKET::NICK, nickname)) {
            cout << "Не удалось отправить ник серверу." << endl;
            closesocket(serverSocket);
            WSACleanup();
            return 1;
        }

        PACKET responseType;
        string responseText;
        if (!recvPacket(serverSocket, responseType, responseText)) {
            cout << "Сервер разорвал соединение." << endl;
            closesocket(serverSocket);
            WSACleanup();
            return 1;
        }

        if (responseType == PACKET::NICK_OK) {
            cout << "[СЕРВЕР] " << responseText << endl;
            nicknameAccepted = true;
        }
        else if (responseType == PACKET::NICK_TAKEN || responseType == PACKET::ERROR_MSG) {
            cout << "[СЕРВЕР] " << responseText << endl;
        }
        else {
            cout << "Неожиданный ответ сервера." << endl;
            closesocket(serverSocket);
            WSACleanup();
            return 1;
        }
    }

    thread receiver(receiveMessages);

    cout << "\nКоманды:" << endl;
    cout << "  обычный текст       - публичное сообщение" << endl;
    cout << "  /msg Ник сообщение  - личное сообщение" << endl;
    cout << "  /quit               - выход из чата" << endl;

    string line;
    while (connected && getline(cin, line)) {
        if (line == "/quit") {
            sendPacket(serverSocket, PACKET::DISCONNECT);
            connected = false;
            shutdown(serverSocket, SD_BOTH);
            break;
        }

        if (line.rfind("/msg ", 0) == 0) {
            string rest = line.substr(5);
            size_t separator = rest.find(' ');

            if (separator == string::npos || separator == 0 ||
                separator + 1 >= rest.size()) {
                cout << "Формат: /msg Ник сообщение" << endl;
                continue;
            }

            string target = rest.substr(0, separator);
            string message = rest.substr(separator + 1);

            if (!sendPacket(serverSocket, PACKET::PRIVATE_MSG,
                joinFields(target, message))) {
                connected = false;
                break;
            }
        }
        else if (!line.empty()) {
            if (!sendPacket(serverSocket, PACKET::PUBLIC_MSG, line)) {
                connected = false;
                break;
            }
        }

        if (!connected) break;
    }

    connected = false;
    shutdown(serverSocket, SD_BOTH);

    if (receiver.joinable()) receiver.join();

    closesocket(serverSocket);
    WSACleanup();
    cout << "Клиент завершил работу." << endl;
    return 0;
}
