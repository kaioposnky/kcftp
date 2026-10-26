#pragma once

#include <string>

namespace kcftp {

class FileController {
public:
    FileController() = default;

    // recebe o comando e o argumento qqe vem d view e execta
    void execute_command(const std::string& command, const std::string& argument);

private:
    void handle_lls();
    void handle_lcd(const std::string& path);
    void handle_ls();
    void handle_cd(const std::string& path);
    void handle_get(const std::string& filename);
    void handle_put(const std::string& filename);
    void handle_clear();
};

} // namespace kcftp