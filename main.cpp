#include <iostream>
#include <thread>

#include <stdlib.h>
#include <unistd.h>
#include <sys/types.h> 
#include <sys/stat.h> 
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <fcntl.h>    
#include <signal.h>

#include <stdexcept>

#include "network.h"
#include "sha1.h"

using namespace std;


void ws_func(int s) 
{ 
    autoclose client_fd = s;

    for (;;)
    {
        auto p = ws::read(client_fd);
        string text(p.payload.begin(), p.payload.end());

        cerr << "Thread: read packet (opcode=" << p.opcode << ", len=" << p.payload.size() << ", text=" << text << ")" << endl; 

        if (p.opcode == ws::close || (p.opcode == ws::text && text == "close")) {
            ws::write(client_fd, ws::close);
            break;
        }
        else if (p.opcode == ws::ping || (p.opcode == ws::text && text == "ping")) {
            ws::write(client_fd, ws::pong, "hello");
        }
        else if (p.opcode == ws::text) {
            char text[] = "qqqqqqqqqqqqqqqqqqqqqqqqqqqqwwwwwwwwwwwwwwwwwwwwwwweeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeddddddddddddddddddddddddddddffffffffffffffffffffffffff";
            ws::write(client_fd, ws::text, text);
        }
    } 
} 


void send_file(int client_fd, const char *name) 
{ 
    off_t offset = 0;
    autoclose file = open(name, O_RDONLY);

    if(file < 0) 
    {
        http::write_header(client_fd, 404, "Not found", {});
        return;
    }

    struct stat st;
    if (fstat(file, &st) != 0)
        throw std::runtime_error("fstat error");

    vector<char> data(st.st_size);
    if (read(file, &data[0], data.size()) != st.st_size)
        throw std::runtime_error("read error");


    http::write_header(client_fd, 200, "OK", 
        {
            {"Content-Type", "text/html; charset=UTF-8"},
            {"Content-Length", to_string(st.st_size)},
        });
    send(client_fd, &data[0], data.size(), 0);
    printf("Trans %s\n\n", name);
}



int main(int argc, char *argv[])  
{ 
    autoclose sock = create_listen_socket(8080);
    signal(SIGPIPE, SIG_IGN);
      
    for(;;) {
        struct sockaddr_in addr;
        socklen_t sin_len = sizeof(addr);

        autoclose client_fd = accept(sock, (struct sockaddr *) &addr, &sin_len);
        if(client_fd == -1) continue;

        cerr << "Сonnected " << inet_ntoa(addr.sin_addr) << ":" << ntohs(addr.sin_port) << " client - " << (int)client_fd << endl;

        try {
            auto r = http::read(client_fd);

            cerr << r.method << " " << r.path << endl;
            for (auto& h : r.headers) {
                cerr << h.first << ": " << h.second << endl;
            }

            cerr << endl;

            if (r.method != "GET") {
                // unsupported
                http::write_header(client_fd, 501, "unsupported", {});
                continue;
            }

            if (r.path == "/") 
            {
                send_file(client_fd, "index.html");
            }
            else if (r.path == "/ws") {
                string key = r.headers["Sec-WebSocket-Key"] + "258EAFA5-E914-47DA-95CA-C5AB0DC85B11";
                auto hash = SHA1(key.c_str(), key.length());

                http::write_header(client_fd, 101, "Switching Protocols", 
                    {
                        {"Upgrade", "websocket"}, 
                        {"Connection", "Upgrade"},
                        {"Sec-WebSocket-Accept", base64_encode(hash)}
                    });

                thread th(ws_func, client_fd.detach());
                th.detach();
            }
            else 
            {
                http::write_header(client_fd, 404, "Not found", {});
            }
        }
        catch (std::exception& e) {
            cerr << "Exception: " << e.what() << endl;
        }
    } 
} 

// gcc -Wall -Wextra -Werror websocketstd.c -o websocketstd -pthread 
