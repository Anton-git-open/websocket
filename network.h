#pragma once

#include <string>
#include <map>
#include <vector>
#include <unistd.h>

using namespace std;

struct autoclose {
    int f = 0;

    autoclose(int f) : f(f) {}
    ~autoclose() {
        if (f > 0)
            close(f);
    }

    int detach() {
        int tmp = f;
        f = 0;
        return tmp;
    }

    operator int() const {
        return f;
    }
};

int create_listen_socket(int port);




namespace http {

    struct request {
        string method;
        string path;
        map<string, string> headers;
        vector<unsigned char> body;    
    };

    request read(int s);

    void write_header(int s, int code, const char* text, const vector<pair<string, string>>& headers);
}


namespace ws {

    struct packet {
        bool fin = false;
        bool masked = false;
        int opcode = 0;
        std::vector<unsigned char> payload;
    };

    enum {
        text = 1,
        close = 8,
        ping = 9,
        pong = 10
    };

    packet read(int s);
    void write(int s, int opcode, const char* data = nullptr);
    void write(int s, int opcode, const unsigned char* payload, size_t len);
}
