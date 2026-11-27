#pragma once
#include "client_layout.hpp"
#include "chat_timestamps.hpp"
#include <cstdint>
namespace ftools::source {
ChatTimestampStatus updateNativeChatTimestamps(const ClientLayout&,bool enabled) noexcept;
void stopNativeChatTimestamps() noexcept;
// Observe the original notification's history insertion. Text is formatted only
// in the chat's rich-text sink, never in notification, speech or network data.
struct ChatTimestampNotification {
    explicit ChatTimestampNotification(void* manager) noexcept;
    ~ChatTimestampNotification();
    ChatTimestampNotification* previous=nullptr;
    ChatTimestamp stamp{};
    std::uint32_t manager=0,beforeCount=0,beforeLast=0;
    bool active=false,stamped=false,nested=false;
};
}
