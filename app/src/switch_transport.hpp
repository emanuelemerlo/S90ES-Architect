// Unisce le porte del sistema e quella del simulatore dell'S90 ES, così l'applicazione si
// può provare anche senza lo strumento: basta scegliere la porta «S90 ES Simulator».
#pragma once

#include "app_log.hpp"
#include "libremidi_transport.hpp"
#include "s90es/simulator.hpp"

#include <functional>
#include <mutex>

class SwitchTransport : public s90es::midi::Transport {
public:
    std::vector<std::string> input_ports() override;
    std::vector<std::string> output_ports() override;
    s90es::Message open(const std::string& in, const std::string& out) override;
    void close() override;
    bool is_open() const override { return active_ && active_->is_open(); }
    // Ogni messaggio passa di qui: è il punto giusto per il traffico MIDI nel log.
    // Il lucchetto serve al MIDI Player, che invia dal suo thread (MPL-10): un messaggio del servizio
    // e una nota del brano non si accavallano mai sulla porta.
    s90es::Message send(s90es::ByteView m) override {
        AppLog::midi("OUT", m);
        if (tap) tap(true, m);
        std::lock_guard lock(io_);
        if (!active_) return s90es::msg("midi.offline");
        return active_->send(m);
    }
    std::vector<s90es::Bytes> receive() override {
        std::vector<s90es::Bytes> in;
        {
            std::lock_guard lock(io_);
            if (!active_) return {};
            in = active_->receive();
        }
        for (const auto& m : in) {
            AppLog::midi("IN ", s90es::ByteView(m.data(), m.size()));
            if (tap) tap(false, s90es::ByteView(m.data(), m.size()));
        }
        return in;
    }
    // Dal thread del MIDI Player: invia subito e tiene una copia per log e monitor, che il thread
    // dell'interfaccia raccoglie con takePlayed() (log e monitor non sono thread-safe).
    bool sendFromPlayer(s90es::ByteView m) {
        {
            std::lock_guard lock(io_);
            if (!active_ || !active_->send(m).empty()) return false;
        }
        std::lock_guard lock(playedMutex_);
        if (played_.size() < 4096) played_.emplace_back(m.begin(), m.end());
        return true;
    }
    // Dal thread della tastiera esterna (porta ausiliaria): come sendFromPlayer, ma in una coda a parte,
    // perché queste note non sono del brano.
    bool sendDirect(s90es::ByteView m) {
        {
            std::lock_guard lock(io_);
            if (!active_ || !active_->send(m).empty()) return false;
        }
        std::lock_guard lock(playedMutex_);
        if (direct_.size() < 4096) direct_.emplace_back(m.begin(), m.end());
        return true;
    }
    std::vector<s90es::Bytes> takeDirect() {
        std::lock_guard lock(playedMutex_);
        std::vector<s90es::Bytes> out;
        out.swap(direct_);
        return out;
    }
    std::vector<s90es::Bytes> takePlayed() {
        std::lock_guard lock(playedMutex_);
        std::vector<s90es::Bytes> out;
        out.swap(played_);
        return out;
    }
    std::uint64_t takeInputDrops() { return system_.takeDroppedMessages(); }

    s90es::midi::Simulator& simulator() { return sim_; }
    // Copia di ogni messaggio per il monitor MIDI (out = inviato)
    std::function<void(bool out, s90es::ByteView)> tap;

private:
    LibremidiTransport system_;
    s90es::midi::Simulator sim_;
    s90es::midi::Transport* active_ = nullptr;
    std::mutex io_, playedMutex_;
    std::vector<s90es::Bytes> played_, direct_;
};
