#include "client/infra/terminal_service.hpp"
// use g++ -std=c++17 -I. client/main.cpp client/infra/terminal_service.cpp -o client_app

int main() {
    kcftp::TerminalService terminal;  // instancia o servico do terminal
    terminal.run();                   // dispara o loop interativo

    return 0;
}

