#include "StableTasks.hpp"
#include "h3-stable/InternalBus.hpp"
#include "h3-review/K151Pins.hpp"
#include <driver/gpio.h>
#include <driver/uart.h>
#include <esp_timer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

// Reads the head servos once per boot. This image cannot move them: no goal
// and no torque-on message is sent anywhere.
namespace koko::h3 {
namespace {
constexpr auto port = UART_NUM_1;
constexpr std::uint32_t staleMs = 250;
std::uint32_t milliseconds() { return static_cast<std::uint32_t>(esp_timer_get_time() / 1000); }

class BoardHead final : public HeadReadIo {
public:
    explicit BoardHead(SharedBusGate& gate) : gate_(gate), motors_(gate, bus_) {}
    PowerResult power(bool on) noexcept override {
        { // Attach once, under the gate like every transfer.
            SharedBusGate::Lease lease(gate_);
            if (!lease) return PowerResult::busy;
            if (!bus_.ready()) return PowerResult::failed;
        }
        return on ? motors_.on() : motors_.off();
    }
    const PowerTrace& trace() const { return motors_.trace(); }
    const ServoLine& seen() const { return seen_; }
    void line(bool open) noexcept override {
        if (open == open_) return;
        if (open) {
            uart_config_t config{};
            config.baud_rate = 1000000;
            config.data_bits = UART_DATA_8_BITS;
            config.parity = UART_PARITY_DISABLE;
            config.stop_bits = UART_STOP_BITS_1;
            config.flow_ctrl = UART_HW_FLOWCTRL_DISABLE;
            config.source_clk = UART_SCLK_DEFAULT;
            if (uart_driver_install(port, 256, 0, 0, nullptr, 0) != ESP_OK) return; // then no servo answers
            open_ = true;
            if (uart_param_config(port, &config) != ESP_OK ||
                uart_set_pin(port, k151_servo_tx, k151_servo_rx, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE) != ESP_OK) line(false);
            else seen_.opened = true;
            return;
        }
        uart_driver_delete(port);
        for (const int pin : {k151_servo_tx, k151_servo_rx}) { // an unpowered servo gets no current from here
            gpio_reset_pin(static_cast<gpio_num_t>(pin));
            gpio_set_pull_mode(static_cast<gpio_num_t>(pin), GPIO_FLOATING);
        }
        open_ = false;
    }
    bool limp(Servo servo) noexcept override {
        std::uint8_t error = 0;
        return exchange(servo_torque(servo, false), 6,
                        [&](const std::uint8_t* data, std::size_t size) { return servo_ack(servo, data, size, error); });
    }
    bool ask(Servo servo, ServoFeedback& out) noexcept override {
        return exchange(servo_ask(servo), servo_reply_size,
                        [&](const std::uint8_t* data, std::size_t size) { return servo_reply(servo, data, size, out); });
    }
private:
    // At most about 5 ms.
    template<class Match>
    bool exchange(const ServoFrame& frame, std::size_t length, Match match) {
        if (!open_) return false;
        uart_flush_input(port);
        if (uart_write_bytes(port, frame.bytes.data(), frame.size) != static_cast<int>(frame.size)) return false;
        ++seen_.sent;
        std::uint8_t data[64];
        std::size_t size = 0;
        bool ok = false;
        for (int tick = 0; !ok && tick < 5 && size < sizeof data; ++tick) {
            const int got = uart_read_bytes(port, data + size, sizeof data - size, pdMS_TO_TICKS(1));
            if (got < 0) return false;
            size += static_cast<std::size_t>(got);
            ok = servo_find(data, size, length, match);
        }
        if (ok) ++seen_.answered;
        seen_.bytes += static_cast<unsigned>(size);
        if (size) { seen_.last = {}; for (std::size_t i = 0; i < size && i < seen_.last.size(); ++i) seen_.last[i] = data[i]; }
        return ok;
    }
    SharedBusGate& gate_;
    MotorBus bus_;
    MotorPower motors_;
    ServoLine seen_{};
    bool open_ = false;
};
struct Head {
    explicit Head(SharedBusGate& gate) : io(gate), review(io, watchdog) {}
    BoardHead io;
    HeadWatchdog watchdog;
    ServoReview review;
};
alignas(Head) unsigned char storage[sizeof(Head)];
Head* head = nullptr;
// From the heap and only for these seconds: the camera needs the internal memory.
constexpr unsigned stackBytes = 4096;
bool started = false;
std::atomic<bool> permitted{false}, finished{false};
std::atomic<std::uint32_t> permittedAt{0};
std::atomic<unsigned> stackFree{0};
std::atomic<ServoResult> outcome{ServoResult::idle};

void run(void*) {
    auto& review = head->review;
    auto wake = xTaskGetTickCount();
    review.begin(milliseconds());
    while (review.busy()) {
        const auto at = permittedAt.load(), now = milliseconds();
        review.step(now, permitted && static_cast<std::int32_t>(now - at) <= static_cast<std::int32_t>(staleMs));
        outcome = review.result();
        vTaskDelayUntil(&wake, pdMS_TO_TICKS(20));
    }
    outcome = review.result();
    stackFree = static_cast<unsigned>(uxTaskGetStackHighWaterMark(nullptr) * sizeof(StackType_t));
    finished = true;
    vTaskDelete(nullptr);
}
}
bool startServoReview(SharedBusGate& gate) {
    if (started) return false;
    permittedAt = milliseconds();
    permitted = true;
    head = new (storage) Head(gate);
    started = xTaskCreate(run, "koko-head", stackBytes / sizeof(StackType_t), nullptr, 2, nullptr) == pdPASS;
    return started; // without memory the next tap tries again
}
void serveServoReview(bool allowed) {
    if (!started || finished) return;
    const auto now = milliseconds();
    if (!allowed) permitted = false; // for good: the reading does not resume
    else permittedAt = now;
    head->watchdog.serve(now, head->io);
}
bool servoReviewBusy() { return started && !finished; }
ServoResult servoReviewResult() { return outcome; }
const ServoReading* servoReading(Servo servo) { return finished ? &head->review.reading(servo) : nullptr; }
const ServoLine* servoLine() { return finished ? &head->io.seen() : nullptr; }
const PowerTrace* servoPowerTrace() { return finished ? &head->io.trace() : nullptr; }
unsigned servoStackFree() { return stackFree; }
}
