#include "client/controller/file_controller.hpp"
#include "client/view/terminal_user_interface.hpp"

int main() {
    kcftp::FileController controller;
    kcftp::TerminalUserInterface ui(controller);

    ui.run();

    return 0;
}