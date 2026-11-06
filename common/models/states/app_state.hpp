#pragma once

#include "common/protocol/packet.hpp"

#include <string>

namespace kcftp {

class AppState {
    protected:
        std::string root_path;      // Raiz permitida para navegação
        std::string current_path;   // Diretorio atualmente em uso
        Address local_mac_address{};      // Endereco MAC do dispositivo
        Address remote_mac_address{}; // Endereço MAC do receptor
        bool transmission_open = false;   // Envio ou recebimento em andamento
        bool session_active = false;

    public:
        virtual ~AppState() = default;

        const std::string& get_root_path() const { return root_path; }
        const std::string& get_current_path() const { return current_path; }
        const Address& get_local_mac_address() const { return local_mac_address; }
        bool is_transmission_open() const { return transmission_open; }
        bool is_session_active() const { return session_active; }

        void set_root_path(std::string path) { root_path = std::move(path); }
        void set_current_path(std::string path) { current_path =
std::move(path); }
        void set_transmission_open(bool open) { transmission_open = open; }
        const Address& get_remote_mac_address() const { return remote_mac_address; }
        void set_local_mac_address(const Address& address) { local_mac_address = address; }
        void set_remote_mac_address(const Address& address) { remote_mac_address = address; }
        void start_session(const Address& remote_address) {
            remote_mac_address = remote_address;
            session_active = true;
        }
        void end_session() {
            session_active = false;
            remote_mac_address = {};
        }
};

}  // namespace kcftp
