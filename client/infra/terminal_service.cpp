#include "client/infra/terminal_service.hpp"

#include <iostream>
#include <sstream>  //precisa pra tokenize, q vai quebrar a linha em palavras

namespace kcftp {

void TerminalService::run() {
    std::string line;  // guarda a linha crua q o usuario digitou

    std::cout << "iniciando terminal service...\n";
    // msgs de boas-vindas e cmds suportados no cliente
    std::cout << "***********Bem-vindo ao KCFTP***********\n";
    std::cout << "Este é um cliente FTP simplificado.\n";
    std::cout << "Comandos disponiveis: lls, lcd, ls, cd, get, put,clear, exit\n\n";

    // loop infinito p/ manter o prompt rodando
    while (true) {
        std::cout << "kcftp> ";
        // tratando interrupcao, tipo ctrl+c, ctrl+d
        if (!std::getline(std::cin, line)) break;

        // se o cara so apertou enter, ignora e volta
        if (line.empty()) continue;

        // transforma a frase num vetor de palavras
        std::vector<std::string> args = tokenize(line);

        // cmd p/ fechar o app, seria legal se ele mandasse um pacote pra fechar o server tmb
        if (args[0] == "exit" || args[0] == "quit") {
            break;
        }

        process_command(args);
    }
    std::cout << "encerrando terminal service...\n";
}

std::vector<std::string> TerminalService::tokenize(const std::string& line) {
    std::vector<std::string> words;
    std::stringstream stream(line);  // joga a string no stream p/ separar por espaco
    std::string word;                // guarda cada palavra q o stream vai separar

    // nao sei como fazer com o caminho, pois tem espaco
    // e o split vai quebrar o caminho em varias palavras, entao vou deixar assim por enquanto
    //  le palavra por palavra pulando espacos
    while (stream >> word) {
        words.push_back(word);  // as vezes da erri ********************
    }
    return words;
}

void TerminalService::process_command(const std::vector<std::string>& args) {
    const std::string& command = args[0];  // pega o nome do cmd, sem copia

    // cmds locais roda direto aqui no cliente, sem chamar o serv
    if (command == "lls") {
        std::cout << "[LOCAL] listando pasta local...\n";
    } else if (command == "lcd") {
        // valida se passou o caminho certo
        if (args.size() < 2) {
            std::cout << "USE: lcd <caminho>\n";
            return;
        }
        std::cout << "[local] mudando pasta local: " << args[1] << "\n";
    }
    //  cmds remotos (vai montar pacote na factory e envia
    else if (command == "ls") {
        std::cout << "[SERVER] listando pasta remota...\n";
    } else if (command == "cd") {
        if (args.size() < 2) {
            std::cout << "USAR: cd <caminho>\n";
            return;
        }
        std::cout << "[SERVER] mudando pasta remota: " << args[1] << "\n";
    } else if (command == "get") {
        if (args.size() < 2) {
            std::cout << "USE: get <nome arquivo>\n";
            return;
        }
        // colocar verbose da transferencia, tipo barra de progresso, tamanho do arquivo, etc
        std::cout << "[SERVER] fazendo download do arquivo: " << args[1] << "\n";
    } else if (command == "put") {
        if (args.size() < 2) {
            std::cout << "USE: put <nome arquivo>\n";
            return;
        }
        std::cout << "[SERVER] fazendo upload do arquivo: " << args[1] << "\n";
    } else if (command == "clear") {
        system("clear");  // faz o terminal escrever clear e limpar
        std::cout << "\n";
        std::cout << "Comandos disponiveis: lls, lcd, ls, cd, get, put,clear, exit\n\n";

    } else {
        // caiu aqui e pq digitou cmd invalido/desconhecido
        std::cout << "Unknown command: " << command << "\n";
    }
}

}  // namespace kcftp