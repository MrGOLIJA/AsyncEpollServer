#include "server.h"

stats_ Server::stats = {};

Server::Server() {
    setupSockets();
    setupEpoll();
}

void Server::setupEpoll() {
    epoll = epoll_create1(0);
    epoll_event event{};
    event.events = EPOLLIN | EPOLLET;
    event.data.fd = TCPSocket;
    epoll_ctl(epoll, EPOLL_CTL_ADD, TCPSocket, &event);

    event.events = EPOLLIN;
    event.data.fd = UDPSocket;
    epoll_ctl(epoll, EPOLL_CTL_ADD, UDPSocket, &event);
}

void Server::setupSockets() {
    TCPSocket = socket(AF_INET, SOCK_STREAM, 0);
    UDPSocket = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    memset(&adr, 0, sizeof(adr));
    adr.sin_family = AF_INET;
    adr.sin_port = htons(1234);
    adr.sin_addr.s_addr = INADDR_ANY;

    int flags = fcntl(TCPSocket, F_GETFL, 0);
    fcntl(TCPSocket, F_SETFL, flags | O_NONBLOCK);

    int opt = 1;
    setsockopt(TCPSocket, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    bind(TCPSocket, (const sockaddr*)&adr, sizeof(adr));
    int uflags = fcntl(UDPSocket, F_GETFL, 0);
    fcntl(UDPSocket, F_SETFL, uflags | O_NONBLOCK);

    bind(UDPSocket, (const sockaddr*)&adr, sizeof(adr));
    listen(TCPSocket, 100);
}

void Server::handleEvents() {
    epoll_event events[MAXEVENTS];
    while (isRun) {
        int wait = epoll_wait(epoll, events, MAXEVENTS, 100);
        for (int i = 0; i < wait; ++i) {
            int handle = events[i].data.fd;

            if (handle == TCPSocket) {
                acceptTCP();
            }
            else if (handle == UDPSocket) {
                UDPdata();
            }
            else if (events[i].events & EPOLLIN) {
                TCPdata(handle);
            }
            else if (events[i].events & EPOLLOUT) {
                auto it = clients.find(handle);
                if (it != clients.end() && !it->second.writeBuff.empty()) {
                    ssize_t sent = send(handle, it->second.writeBuff.data(),
                        it->second.writeBuff.size(), 0);
                    if (sent > 0) {
                        it->second.writeBuff.erase(0, sent);
                    }

                    if (it->second.writeBuff.empty()) {
                        epoll_event ev{};
                        ev.events = EPOLLIN | EPOLLET;
                        ev.data.fd = handle;
                        epoll_ctl(epoll, EPOLL_CTL_MOD, handle, &ev);
                    }
                }
            }
        }
    }
}

void Server::acceptTCP() {
    sockaddr_in client_adr{};
    socklen_t len = sizeof(client_adr);

    while (1) {
        int clientHandle = accept4(TCPSocket, (sockaddr*)&client_adr, &len, SOCK_NONBLOCK);
        if (clientHandle == -1) {
            if (errno == EAGAIN || errno == EWOULDBLOCK) break;
            perror("accept4");
            break;
        }

        Clients client{};
        client.handle = clientHandle;
        client.type = Type::TCP;
        client.adr = client_adr;
        clients[clientHandle] = client;

        epoll_event event{};
        event.events = EPOLLIN | EPOLLET | EPOLLRDHUP;
        event.data.fd = clientHandle;
        epoll_ctl(epoll, EPOLL_CTL_ADD, clientHandle, &event);
        stats.allConnection++;
        stats.currentConnection++;
    }
}

void Server::TCPdata(int clientHandle) {
    auto it = clients.find(clientHandle);
    if (it == clients.end()) return;

    while (1) {
        char buffer[SIZEBUFFER];
        ssize_t read = recv(clientHandle, buffer, sizeof(buffer), 0);

        if (read > 0) {
            it->second.readBuff.append(buffer, read);
            size_t pos;
            while ((pos = it->second.readBuff.find('\n')) != std::string::npos) {
                std::string command = it->second.readBuff.substr(0, pos);
                it->second.readBuff.erase(0, pos + 1);
                std::cout << "33";
                if (!command.empty() && command.back() == '\r') {
                    command.pop_back();
                }
                makeOut(&it->second, command);
            }
        }
        else if (read == 0) {
            close(clientHandle);
            clients.erase(clientHandle);
            stats.currentConnection--;
            break;
        }
        else if (read == -1) {
            if (errno == EAGAIN || errno == EWOULDBLOCK) {
                break;
            }
            else {
                perror("recv");
                close(clientHandle);
                clients.erase(clientHandle);
                stats.currentConnection--;
                break;
            }
        }
    }
}

void Server::UDPdata() {
    sockaddr_in client_adr{};
    socklen_t len = sizeof(client_adr);

    while (1) {
        char buffer[SIZEBUFFER];
        ssize_t read = recvfrom(UDPSocket, buffer, sizeof(buffer), 0,
            (sockaddr*)&client_adr, &len);

        if (read > 0) {
            Clients client{};
            client.handle = UDPSocket;
            client.type = Type::UDP;
            client.adr = client_adr;

            makeOut(&client, std::string(buffer, read));

            stats.allConnection++;
        }
        else if (read == -1) {
            if (errno == EAGAIN || errno == EWOULDBLOCK) {
                break;
            }
            else {
                perror("recvfrom");
                break;
            }
        }
    }
}

void Server::makeOut(Clients* client, std::string message) {
    std::cout << "Processing command: '" << message << "' from "
        << (client->type == Type::TCP ? "TCP" : "UDP") << " client\n";
    std::string out;
    if (message[0] == '/') {
        if (message == "/time") {
            time_t now = time(nullptr);
            char time_str[64];
            strftime(time_str, sizeof(time_str), "%Y-%m-%d %H:%M:%S", localtime(&now));
            out = time_str;
        }
        else if (message == "/stats") {
            out = "All connections: " + std::to_string(stats.allConnection) +
                "\nCurrent connections: " + std::to_string(stats.currentConnection);
        }
        else if (message == "/shutdown") {
            out = "Server shutting down...";
            stopServer();
        }
        else {
            out = "Unknown command";
        }
    }
    else {
        out = message;
    }

    sendOut(client, out);
}

void Server::sendOut(Clients* client, std::string message) {
    if (client->type == Type::TCP) {
        client->writeBuff += message + "\n";

        if (client->writeBuff.size() == message.size() + 1) {
            ssize_t sent = send(client->handle, client->writeBuff.data(),
                client->writeBuff.size(), MSG_DONTWAIT);

            if (sent > 0) {
                client->writeBuff.erase(0, sent);
            }

            if (!client->writeBuff.empty()) {
                epoll_event ev{};
                ev.events = EPOLLIN | EPOLLET | EPOLLOUT;
                ev.data.fd = client->handle;
                epoll_ctl(epoll, EPOLL_CTL_MOD, client->handle, &ev);
            }
        }
    }
    else {
        sendto(UDPSocket, message.c_str(), message.size(), 0,
            (sockaddr*)&client->adr, sizeof(client->adr));
    }
}


void Server::runServer() {
    if (!isRun) {
        isRun = true;
        mainThread = std::thread([this]() {
            handleEvents();
            });
    }
}

void Server::stopServer() {
    if (!isRun) return;
    isRun = false;
    if (mainThread.joinable()) {
        mainThread.join();
    }
    for (auto& [handle, client] : clients) {
        close(handle);
    }
    stats.currentConnection = 0;
    exit(0);
}


Server::~Server() {
    if (isRun) {
        stopServer();
    }
}
