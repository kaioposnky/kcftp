#pragma once

#include <string>
#include <vector>  

namespace kcftp {

class TerminalService {
   public:
    TerminalService() = default;  // construtor default, sem argumentos

    // roda o loop principal do terminal esperando os cmds
    void run();

   private:
    // quebra a linha digitada em palavras cmd + args
    std::vector<std::string> tokenize(const std::string& line);

    // processa o cmd q o usuario mandou
    void process_command(const std::vector<std::string>& args);
};

}  // namespace kcftp