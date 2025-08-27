#include <sys/types.h> 
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <fcntl.h>    
#include <string.h>    


#include <vector>
#include <stdexcept>

#include <string>
#include <map>
#include <vector>
#include <sstream>

#include "network.h"

using namespace std;


void recv_all(int s, unsigned char* data, size_t len) {
    size_t ready = 0;

    while (ready < len) {
        int res = recv(s, data + ready, len - ready, 0);
        if (res == 0)
            throw std::runtime_error("connection closed by client");
        if (res == -1 && errno != EINTR)
            throw std::runtime_error("recv error");
        if (res > 0)
            ready += res;
    }
}

std::string recv_http_line(int s) {
    std::string res;

    while (res.length() < 2 || res[res.length() - 2] != '\r' || res[res.length() - 1] != '\n') {
        unsigned char c = 0;
        recv_all(s, &c, 1);
        res.push_back(c);
    }

    res.pop_back();
    res.pop_back();
    return res;
}


int create_listen_socket(int port) {
    int sock = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (sock < 0) 
        throw std::runtime_error("socket error");
 
    int one = 1;
    setsockopt(sock, SOL_SOCKET, SO_REUSEADDR, &one, sizeof(int));

    struct sockaddr_in svr_addr;

    svr_addr.sin_family = AF_INET;
    svr_addr.sin_addr.s_addr = INADDR_ANY;
    svr_addr.sin_port = htons(port);

    if (bind(sock, (struct sockaddr *) &svr_addr, sizeof(svr_addr)) == -1) 
    {
        close(sock);
        throw std::runtime_error("bind error");
    }
 
    if (listen(sock, 5) == -1) 
    {
        close(sock);
        throw std::runtime_error("listen error");
    }

    return sock;
}



http::request http::read(int s) {
    request r;
    auto str = recv_http_line(s);

    auto path = str.find(' ');
    auto proto = str.find(' ', path + 1);

    if (path == string::npos || proto == string::npos)
        throw std::runtime_error("invalid http request");

    r.method = str.substr(0, path);
    r.path = str.substr(path + 1, proto - path - 1);

    for (;;) {
        str = recv_http_line(s);
        if (str.length() == 0) break;
        auto sep = str.find(": ");
        r.headers[str.substr(0, sep)] = str.substr(sep + 2);
    }

    return r;
}

void http::write_header(int s, int code, const char* text, const vector<pair<string, string>>& headers) {
    stringstream str;
    str << "HTTP/1.1 " << code << " " << text << "\r\n";
    for (const auto& p : headers) {
        str << p.first << ":" << p.second << "\r\n";
    }

    str << "\r\n";

    auto data = str.str();
    send(s, data.c_str(), data.size(), MSG_NOSIGNAL);
}


ws::packet ws::read(int s) {
    unsigned char header[2];

    recv_all(s, header, sizeof(header));

    packet p;
    p.fin = (header[0] >> 7) & 0x1;
    p.masked = (header[1] >> 7) & 0x1;
    p.opcode = header[0] & 0x0F;

    unsigned char mask[4] = {0};
    unsigned long len = header[1] & 0x7f;

    if (len == 126) {
        unsigned char biglen[2];
        recv_all(s, biglen, sizeof(biglen));
        len = biglen[0] * 265 + biglen[1];
    }
    else if (len == 127) 
    {
        unsigned char biglen[4];
        recv_all(s, biglen, sizeof(biglen));
        len = (biglen[0] << 24) + (biglen[1] << 16) + (biglen[1] << 2) + biglen[3];
    }

    if (p.masked) {
        recv_all(s, mask, sizeof(mask));
    }

    p.payload.resize(len);
    recv_all(s, &(p.payload[0]), len);

    if (p.masked) {
        for (int i = 0; i < len; i++) {
            p.payload[i] ^= mask[i % 4];
        }
    }

    return p;
}

void ws::write(int s, int opcode, const char* text) {
    size_t len = (text != nullptr) ? strlen(text) : 0;
    write(s, opcode, (const unsigned char*)text, len);
}

void ws::write(int s, int opcode, const unsigned char* payload, size_t len) {
    vector<unsigned char> data;
    data.push_back(0x80 | opcode);

    if (len < 126) {
        data.push_back(len);
    }
    else if (len <= 0xffff) {
        data.push_back(126);
        data.push_back(len >> 8);
        data.push_back(len & 0xff);
    }
    else {
        data.push_back(127);
        data.push_back((len >> 24) & 0xff);
        data.push_back((len >> 16) & 0xff);
        data.push_back((len >> 8) & 0xff);
        data.push_back(len & 0xff);                
    }

    if (len > 0)
        data.insert(data.end(), payload, payload + len);

    send(s, &data[0], data.size(), MSG_NOSIGNAL);
}
