#include "switch_transport.hpp"

using s90es::midi::Simulator;

std::vector<std::string> SwitchTransport::input_ports() {
    auto p = system_.input_ports();
    if (!sim_.unplugged) p.push_back(Simulator::kPortName);  // come una porta vera: sparisce quando è «staccato»
    return p;
}

std::vector<std::string> SwitchTransport::output_ports() {
    auto p = system_.output_ports();
    if (!sim_.unplugged) p.push_back(Simulator::kPortName);  // come una porta vera: sparisce quando è «staccato»
    return p;
}

s90es::Message SwitchTransport::open(const std::string& in, const std::string& out) {
    close();
    std::lock_guard lock(io_);
    bool sim = in == Simulator::kPortName || out == Simulator::kPortName;
    active_ = sim ? static_cast<s90es::midi::Transport*>(&sim_) : &system_;
    auto e = active_->open(in, out);
    if (!e.empty()) active_ = nullptr;
    return e;
}

void SwitchTransport::close() {
    std::lock_guard lock(io_);
    if (active_) active_->close();
    active_ = nullptr;
}
