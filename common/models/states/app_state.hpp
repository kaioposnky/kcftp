#pragma once

#include "common/protocol/packet.hpp"

#include <string>

namespace kcftp {

class AppState {
    protected:
        std::string current_path;   // Diretorio atualmente em uso
        Address local_mac_address{};      // Endereco MAC do dispositivo
        bool transmission_open = false;   // Envio ou recebimento em andamento

    public:
        virtual ~AppState() = default;

        const std::string& get_current_path() const { return current_path; }
        const Address& get_mac_address() const { return local_mac_address; }
        bool is_transmission_open() const { return transmission_open; }

        void set_current_path(std::string path) { current_path =
std::move(path); }
        void set_mac_address(Address address) { local_mac_address = address; }
        void set_transmission_open(bool open) { transmission_open = open; }
};

}  // namespace kcftp
