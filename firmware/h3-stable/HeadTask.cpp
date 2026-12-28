#include "StableTasks.hpp"
#include "h3-stable/InternalBus.hpp"
#include "h3-review/K151Pins.hpp"
#include <driver/gpio.h>
#include <driver/uart.h>
#include <esp_timer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <new>

// Runs one protected head move in its own task. The one file that sends moves to
// the servos.
namespace koko::h3 {
namespace {
constexpr auto port = UART_NUM_1;
constexpr std::uint32_t staleMs = 250;
// Where a move may start, for example after a hand turned the head. The targets
// stay inside the smaller range of the planner. The owner chose the top speed in 4.7b2.
constexpr HeadLimits startLimits{700, -20, 600, 350};
std::uint32_t milliseconds() { return static_cast<std::uint32_t>(esp_timer_get_time() / 1000); }

class BoardHead final : public HeadIo {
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
    bool limp(Servo servo) noexcept override { return tell(servo, servo_torque(servo, false)); }
    bool hold(Servo servo) noexcept override { return tell(servo, servo_torque(servo, true)); }
    bool goal(Servo servo, int raw, std::uint16_t timeMs) noexcept override {
        ServoFrame frame;
        return servo_goal(servo, raw, timeMs, frame) && tell(servo, frame);
    }
    bool ask(Servo servo, ServoFeedback& out) noexcept override {
        return exchange(servo_ask(servo), servo_reply_size,
                        [&](const std::uint8_t* data, std::size_t size) { return servo_reply(servo, data, size, out); });
    }
private:
    // A servo error in the answer is judged from the next reading.
    bool tell(Servo servo, const ServoFrame& frame) {
        std::uint8_t error = 0;
        return exchange(frame, 6, [&](const std::uint8_t* data, std::size_t size) { return servo_ack(servo, data, size, error); });
    }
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
    explicit Head(SharedBusGate& gate) : io(gate), drive(io, watchdog, startLimits) {}
    BoardHead io;
    HeadWatchdog watchdog;
    HeadDrive drive;
    StallPatience patience;
};
alignas(Head) unsigned char storage[sizeof(Head)];
Head* head = nullptr;
// From the heap and only during a move: the camera needs the internal memory.
constexpr unsigned stackBytes = 4096;
unsigned moves = 0;
std::atomic<HeadFault> raised{HeadFault::none};
// moving: the task owns head and report, except for the watchdog.
std::atomic<bool> moving{false}, permitted{false}, waiting{false};
std::atomic<int> stick{0}; // yaw * 256 + pitch, each plus 100
bool arrived = false;
std::atomic<std::uint32_t> permittedAt{0};
HeadReport report;

void run(void*) {
    auto& drive = head->drive;
    auto wake = xTaskGetTickCount();
    bool stopped = false, told = false;
    while (drive.busy()) {
        const auto at = permittedAt.load(), now = milliseconds();
        const bool allowed = permitted && static_cast<std::int32_t>(now - at) <= static_cast<std::int32_t>(staleMs);
        stopped = stopped || !allowed;
        if (!waiting) drive.go();
        const int held = stick;
        drive.steer(now, held / 256 - 100, held % 256 - 100);
        drive.step(now, allowed);
        // At once: a move whose power does not go off never ends.
        if (!told && drive.fault() != HeadFault::none) { told = true; if (const auto fault = head->patience.judge(drive.fault()); fault != HeadFault::none) raised = fault; }
        vTaskDelayUntil(&wake, pdMS_TO_TICKS(20));
    }
    waiting = false;
    arrived = drive.completed();
    if (arrived) head->patience.finished();
    auto totals = report.totals;
    totals.add(drive);
    report = {drive.fault() != HeadFault::none ? head_fault_name(drive.fault()) : drive.completed() ? "done" : stopped ? "stopped" : "dropped",
              drive.from(), drive.pose(), {drive.reading(Servo::yaw), drive.reading(Servo::pitch)}, drive.wokeMs(), drive.lag(),
              head->io.seen(), head->io.trace(), static_cast<unsigned>(uxTaskGetStackHighWaterMark(nullptr) * sizeof(StackType_t)), totals};
    moving = false;
    vTaskDelete(nullptr);
}
}
bool cutHeadPower(SharedBusGate& gate) {
    if (moving) return false;
    if (!head) head = new (storage) Head(gate);
    return head->io.power(false) == PowerResult::ok;
}
bool startHeadMove(SharedBusGate& gate, const HeadPath& path) {
    if (moving) return false;
    if (!head) head = new (storage) Head(gate);
    const auto now = milliseconds();
    // After a fault the caller asks again only when the owner recovered it.
    if (head->drive.busy() || (head->drive.fault() != HeadFault::none && !head->drive.recover()) || !head->drive.begin(now, path)) return false;
    permittedAt = now;
    permitted = moving = true;
    waiting = path.wait;
    steerHead(0, 0);
    arrived = false;
    if (xTaskCreate(run, "companion-head", stackBytes / sizeof(StackType_t), nullptr, 2, nullptr) != pdPASS) {
        head->drive.step(now, false); // nothing was switched on
        report.result = "memory";
        moving = waiting = false;
        return false;
    }
    ++moves;
    return true;
}
void serveHeadMove(bool allowed) {
    if (!moving) return;
    const auto now = milliseconds();
    if (!allowed) permitted = false; // for good: a stopped move does not go on
    else permittedAt = now;
    head->watchdog.serve(now, head->io);
}
bool headMoving() { return moving; }
bool headWaiting() { return moving && waiting; }
void goHead() { waiting = false; }
void steerHead(int yaw, int pitch) { stick = (yaw + 100) * 256 + pitch + 100; }
bool headArrived() { return !moving && arrived; }
unsigned headMoves() { return moves; }
HeadPose headPose() { return moving ? HeadPose{} : report.to; }
HeadFault takeHeadFault() { return raised.exchange(HeadFault::none); }
const HeadReport* headReport() { return moving ? nullptr : &report; }
}
