#pragma once
#include <sys/epoll.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <fcntl.h>
#include <unistd.h>
#include <cstring>
#include <cstdlib>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <iostream>
#include <unordered_map>
#include <thread>
#include <vector>
#include <string>
#include <chrono>
#include <atomic>

#define MAX_PATH 260
#define MAXEVENTS 100
#define SIZEBUFFER 4096

enum class Type {TCP=0,UDP=1};

struct stats_ {
	std::atomic<int> allConnection;
	std::atomic<int> currentConnection;
};

struct Clients{
    int handle;
    Type type;
    std::string readBuff;
    std::string writeBuff;
    sockaddr_in adr;
};

class Server {
public:
	Server();
	~Server();
	void runServer();
	void stopServer();
private:
    void setupEpoll();
    void setupSockets();
    void handleEvents();
    void acceptTCP();
    void TCPdata(int clientHandle);
    void UDPdata();
    void makeOut(Clients* client, std::string message);
    void sendOut(Clients* client, std::string message);
	void messageHandler(int client_socket,std::string message,Type type);
	bool isRun = false;
	static stats_ stats;
	void listenConnectionTCP(int client_socket);
	std::thread mainThread;
	std::vector<std::thread> threads;
	std::unordered_map<int,Clients> clients;
	int epoll;
	int TCPSocket;
	int UDPSocket;
	struct sockaddr_in adr;
};
