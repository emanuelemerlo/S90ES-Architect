#include "libremidi_transport.hpp"

#include <libremidi/libremidi.hpp>

using s90es::Bytes;
using s90es::Message;
using s90es::msg;

LibremidiTransport::LibremidiTransport() = default;
LibremidiTransport::~LibremidiTransport() { close(); }

std::vector<std::string> LibremidiTransport::input_ports() {
    std::vector<std::string> names;
    libremidi::observer obs;
    for (const auto& p : obs.get_input_ports()) names.push_back(p.display_name);
    return names;
}

std::vector<std::string> LibremidiTransport::output_ports() {
    std::vector<std::string> names;
    libremidi::observer obs;
    for (const auto& p : obs.get_output_ports()) names.push_back(p.display_name);
    return names;
}

Message LibremidiTransport::open(const std::string& in, const std::string& out) {
    close();
    libremidi::observer obs;
    std::optional<libremidi::input_port> ip;
    std::optional<libremidi::output_port> op;
    for (const auto& p : obs.get_input_ports())
        if (p.display_name == in) ip = p;
    for (const auto& p : obs.get_output_ports())
        if (p.display_name == out) op = p;
    if (!ip) return msg("midi.port_unavailable", in);
    if (!op) return msg("midi.port_unavailable", out);

    libremidi::input_configuration conf;
    conf.on_message = [this](const libremidi::message& m) {
        std::lock_guard lock(mutex_);
        if (queue_.size() < kMaxQueuedMessages) queue_.emplace_back(m.bytes.begin(), m.bytes.end());
        else ++droppedMessages_;
    };
    conf.ignore_sysex = false;  // i SysEx sono il protocollo dello strumento
    conf.ignore_timing = true;
    conf.ignore_sensing = true;
    in_ = std::make_unique<libremidi::midi_in>(conf, libremidi::midi_in_configuration_for(obs));
    out_ = std::make_unique<libremidi::midi_out>(libremidi::output_configuration{},
                                                 libremidi::midi_out_configuration_for(obs));
    if (auto e = in_->open_port(*ip, "S90ES Architect"); e != stdx::error{} || !in_->is_port_connected()) {
        close();
        return msg("midi.port_busy", in);
    }
    if (auto e = out_->open_port(*op, "S90ES Architect"); e != stdx::error{} || !out_->is_port_connected()) {
        close();
        return msg("midi.port_busy", out);
    }
    return {};
}

void LibremidiTransport::close() {
    if (in_) in_->close_port();
    if (out_) out_->close_port();
    in_.reset();
    out_.reset();
    std::lock_guard lock(mutex_);
    queue_.clear();
    droppedMessages_ = 0;
}

bool LibremidiTransport::is_open() const { return in_ && out_; }

Message LibremidiTransport::send(s90es::ByteView m) {
    if (!out_) return msg("midi.offline");
    if (auto e = out_->send_message(m.data(), m.size()); e != stdx::error{}) return msg("midi.port_unavailable", "MIDI OUT");
    return {};
}

std::vector<Bytes> LibremidiTransport::receive() {
    std::lock_guard lock(mutex_);
    std::vector<Bytes> r;
    r.swap(queue_);
    return r;
}

std::uint64_t LibremidiTransport::takeDroppedMessages() {
    std::lock_guard lock(mutex_);
    const auto dropped = droppedMessages_;
    droppedMessages_ = 0;
    return dropped;
}

// ---- Porte ausiliarie ----

LibremidiAux::LibremidiAux() : forwarder_([this] { forwardLoop(); }) {}

LibremidiAux::~LibremidiAux() {
    close();
    {
        std::lock_guard lock(fwdMutex_);
        stop_ = true;
    }
    fwdCv_.notify_all();
    forwarder_.join();
}

void LibremidiAux::forwardLoop() {
    std::vector<Bytes> batch;
    for (;;) {
        {
            std::unique_lock lock(fwdMutex_);
            fwdCv_.wait(lock, [this] { return stop_ || !fwd_.empty(); });
            if (stop_) return;
            batch.swap(fwd_);
        }
        for (const auto& m : batch) {
            const s90es::ByteView v(m.data(), m.size());
            if (directThru) send(v);
            if (direct) direct(v);
        }
        batch.clear();
    }
}

Message LibremidiAux::openIn(const std::string& name) {
    if (in_) in_->close_port();
    in_.reset();
    {
        std::lock_guard lock(mutex_);
        queue_.clear();
    }
    if (name.empty()) return {};
    libremidi::observer obs;
    std::optional<libremidi::input_port> ip;
    for (const auto& p : obs.get_input_ports())
        if (p.display_name == name) ip = p;
    if (!ip) return msg("midi.port_unavailable", name);
    libremidi::input_configuration conf;
    conf.on_message = [this](const libremidi::message& m) {
        if (m.bytes.empty()) return;
        // Qui solo copie in memoria: gli invii li fa forwardLoop
        if (directThru || direct) {
            {
                std::lock_guard lock(fwdMutex_);
                if (fwd_.size() < 4096) fwd_.emplace_back(m.bytes.begin(), m.bytes.end());
            }
            fwdCv_.notify_one();
        }
        std::lock_guard lock(mutex_);
        if (queue_.size() < 4096) queue_.emplace_back(m.bytes.begin(), m.bytes.end());
    };
    conf.ignore_sysex = false;
    conf.ignore_timing = true;
    conf.ignore_sensing = true;
    in_ = std::make_unique<libremidi::midi_in>(conf, libremidi::midi_in_configuration_for(obs));
    if (auto e = in_->open_port(*ip, "S90ES Architect aux"); e != stdx::error{} || !in_->is_port_connected()) {
        in_.reset();
        return msg("midi.port_busy", name);
    }
    return {};
}

Message LibremidiAux::openOut(const std::string& name) {
    std::lock_guard lock(outMutex_);
    if (out_) out_->close_port();
    out_.reset();
    if (name.empty()) return {};
    libremidi::observer obs;
    std::optional<libremidi::output_port> op;
    for (const auto& p : obs.get_output_ports())
        if (p.display_name == name) op = p;
    if (!op) return msg("midi.port_unavailable", name);
    out_ = std::make_unique<libremidi::midi_out>(libremidi::output_configuration{}, libremidi::midi_out_configuration_for(obs));
    if (auto e = out_->open_port(*op, "S90ES Architect aux"); e != stdx::error{} || !out_->is_port_connected()) {
        out_.reset();
        return msg("midi.port_busy", name);
    }
    return {};
}

void LibremidiAux::close() {
    openIn({});
    openOut({});
}

Message LibremidiAux::send(s90es::ByteView m) {
    std::lock_guard lock(outMutex_);
    if (!out_) return msg("midi.offline");
    if (auto e = out_->send_message(m.data(), m.size()); e != stdx::error{}) return msg("midi.port_unavailable", "AUX OUT");
    return {};
}

std::vector<Bytes> LibremidiAux::receive() {
    std::lock_guard lock(mutex_);
    std::vector<Bytes> r;
    r.swap(queue_);
    return r;
}
