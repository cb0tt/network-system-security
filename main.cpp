//run server and client in one process using threads (Winsock2)
/* because im not in unix or linux the original program would not run using that package,
    so i used winsock which works with windows
*/
#include <winsock2.h>
#include <iostream>
#include <thread>
#include <chrono>
#pragma comment(lib, "ws2_32.lib")

/* make_listen_socket
  - creates socket, binds it to the given port, and puts it into listening mode.
  - used by the server thread to wait for client connections.
*/
SOCKET make_listen_socket(uint16_t port) {
    SOCKET s = socket(AF_INET, SOCK_STREAM, 0);

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port   = htons(port);
    addr.sin_addr.s_addr = htonl(INADDR_ANY);

    bind(s, reinterpret_cast<sockaddr*>(&addr), sizeof(addr));
    listen(s, 5);

    return s;
}




/* echo_session
   - Runs an echo loop with a connected client:
   - Receives data from the client
   - sends the same data back (echo)
   - stops if the client sends the stop_token (e.g., "quit")
*/
void echo_session(SOCKET client, const std::string& stop_token)
{
    char buf[1024];

    while (true) {
        //Receive from client
        int n = recv(client, buf, sizeof(buf) - 1, 0);
        if (n <= 0) {
            break;
        }
        buf[n] = '\0';
        std::string message(buf);

        // Echo back to client
        send(client, buf, n, 0);

        while (!message.empty() && (message.back() == '\r' || message.back() == '\n')) {
    message.pop_back();
        }

        if (message == stop_token) {
            std::cout << "Stopping, closing session.\n";
            break;
        }


    }
    shutdown(client, SD_BOTH);
    closesocket(client);

}




/* server_thread
   - opens a listening socket on port 8080
   - passes the client socket into echo_session (loop until stop_token)
   - closes sockets when finished
*/
void server_thread() {
    SOCKET listenSock = make_listen_socket(8080);
    if (listenSock == INVALID_SOCKET) return;

    SOCKET client = accept(listenSock, nullptr, nullptr);
    if (client == INVALID_SOCKET) {
        std::cerr << "accept() failed: " << WSAGetLastError() << "\n";
        closesocket(listenSock);
        return;
    }
    std::cout << "start typing :)\n";
    echo_session(client, "quit");   //replace single recv/send with full echo loop

    closesocket(listenSock);
}




/* client_thread
   - waits so server is ready
   - reads user input from terminal
   - sends input to server and waits for echo
   - prints echoed data until user types stop_token
*/
void client_thread() {
    std::this_thread::sleep_for(std::chrono::milliseconds(200)); // added small delay so server to ensure listening

    SOCKET s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (s == INVALID_SOCKET) return;

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port   = htons(8080);
    addr.sin_addr.s_addr = inet_addr("127.0.0.1");

    if (connect(s, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) == SOCKET_ERROR) {
        closesocket(s);
        return;
    }

    std::string line;
    char buf[1024];

    while (std::getline(std::cin, line)) {           //reads user input repeatedly
        std::string payload = line + "\n";
        if (send(s, payload.data(), static_cast<int>(payload.size()), 0) == SOCKET_ERROR) break;

        if (line == "quit") break;

        int n = recv(s, buf, sizeof(buf) - 1, 0);    // wait for echo from server
        if (n <= 0) break;
        buf[n] = '\0';
        std::cout << buf;                            // print echoed
    }

    shutdown(s, SD_BOTH);
    closesocket(s);
}




/* client_repl
   - connects to server_ip:port
   - read, eval and print loop)
   - sends each line to server, prints the echo
*/
void client_repl(const char* server_ip, uint16_t port, const std::string& stop_token);
void client_repl(const char* server_ip, uint16_t port, const std::string& stop_token) {
    // create socket
    SOCKET s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (s == INVALID_SOCKET) {
        std::cerr << "socket() failed: " << WSAGetLastError() << "\n";
        return;
    }

    // build server address
    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port   = htons(port);
    addr.sin_addr.s_addr = inet_addr(server_ip);  // something like "127.0.0.1"

    // connect
    if (connect(s, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) == SOCKET_ERROR) {
        std::cerr << "connect() failed: " << WSAGetLastError() << "\n";
        closesocket(s);
        return;
    }

    std::cout << "Connected to " << server_ip << ":" << port << "\n";
    std::cout << "Type messages; '" << stop_token << "' to stop.\n";

    // repl loop
    std::string line;
    char buf[1024];

    while (true) {
        std::cout << "> ";
        if (!std::getline(std::cin, line)) {
            break;
        }
        std::string payload = line + "\n";
        int sent = send(s, payload.data(), static_cast<int>(payload.size()), 0);
        if (sent == SOCKET_ERROR) {
            std::cerr << "send() failed: " << WSAGetLastError() << "\n";
            break;
        }
        if (line == stop_token) {
            break;
        }
        // receive echo back (
        int n = recv(s, buf, sizeof(buf) - 1, 0);
        if (n <= 0) {
            // Server closed or error
            if (n < 0) std::cerr << "recv() failed: " << WSAGetLastError() << "\n";
            break;
        }
        buf[n] = '\0';
        // print what server echoed
        std::cout << "< " << buf;
    }
    shutdown(s, SD_BOTH);
    closesocket(s);
}




/* main
   - Initializes Winsock
   - Launches server and client threads (so both run in one process)
   - Waits for both threads to finish
   - Cleans up Winsock
*/
int main() {
    WSADATA wsaData;
    WSAStartup(MAKEWORD(2,2), &wsaData);

    std::thread tServer(server_thread);
    std::thread tClient(client_thread);

    tServer.join();
    tClient.join();

    WSACleanup();
    return 0;
}
