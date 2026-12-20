#include <iostream>
#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <cstring>
#include <arpa/inet.h>
using namespace std;

int main()
{
    int socket_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (socket_fd < 0)
    {
        cout << "Error while creating socket" << endl;
        return -1;
    }
    struct sockaddr_in address;
    memset(&address, 0, sizeof(address));

    // build address object
    address.sin_family = AF_INET;
    address.sin_port = htons(8080);
    inet_pton(AF_INET, "127.0.0.1", &address.sin_addr);

    // bind the address to the socket endpoint
    if (bind(socket_fd, (struct sockaddr *)&address, sizeof(address)) < 0)
    {
        perror("bind failed");
        close(socket_fd);
        return 1;
    }
    // Listen
    if (listen(socket_fd, 5) < 0)
    {
        perror("listen");
        close(socket_fd);
        return 1;
    }
    std::cout << "Server listening on 127.0.0.1:8080\n";
}