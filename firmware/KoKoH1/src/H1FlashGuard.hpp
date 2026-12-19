#pragma once
namespace koko::h1 {
// True only if the Arduino startup NVS initialization was intercepted.
bool startupNvsWasBlocked() noexcept;
}
