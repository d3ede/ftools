#pragma once
#include "client_layout.hpp"
#include "chat_timestamps.hpp"
#include <cstdint>
namespace ftools::source {
ChatTimestampStatus updateNativeChatTimestamps(const ClientLayout&,bool enabled) noexcept;
ChatDisplayStatus updateNativeChatDisplay(const ClientLayout&,bool timestamps,bool guildColor,int preset,std::uint32_t notice=0) noexcept;
void stopNativeChatTimestamps() noexcept;
// Observe the original notification's history insertion. Text is formatted only
// in the chat's rich-text sink, never in notification, speech or network data.
struct ChatTimestampNotification {
    explicit ChatTimestampNotification(void* manager,std::uint32_t channel=0) noexcept;
    ~ChatTimestampNotification();
    ChatTimestampNotification* previous=nullptr;
    ChatTimestamp stamp{};
    std::uint32_t manager=0,beforeCount=0,beforeLast=0;
    std::uint32_t channel=0;
    bool active=false,stamped=false,nested=false;
};
}
