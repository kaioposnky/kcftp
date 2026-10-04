#include <chrono>
#include <cstdint>
#include <ratio>
#include <thread>
#include "timeout_service.hpp"

namespace kcftp {

TimeoutService::TimeoutService(){
            resetTimeout();
        }

bool TimeoutService::checkTimeout(){
        if(CHECK_DELAY * times_tried > TIMEOUT_TIME){
            resetTimeout();
            return true; // retorna falso se der timeout
        }
        const std::chrono::duration<uint16_t, std::ratio<1>> time_to_sleep(CHECK_DELAY);
        std::this_thread::sleep_for(time_to_sleep);
        return false;
    }

void TimeoutService::resetTimeout(){
        times_tried = 0;
    }
};

}
