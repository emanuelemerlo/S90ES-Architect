// Trasporto MIDI del sistema operativo con libremidi (specifica 01, MIDI-01 e MIDI-15).
// I messaggi arrivano su un thread di libremidi e si raccolgono in una coda protetta;
// il servizio li legge con receive() dal thread dell'interfaccia.
#pragma once

#include "s90es/midi.hpp"

#include <atomic>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>

namespace libremidi {
class midi_in;
class midi_out;
}  // namespace libremidi

class LibremidiTransport : public s90es::midi::Transport {
public:
    LibremidiTransport();
    ~LibremidiTransport() override;

    std::vector<std::string> input_ports() override;
    std::vector<std::string> output_ports() override;
    s90es::Message open(const std::string& in, const std::string& out) override;
    void close() override;
    bool is_open() const override;
    s90es::Message send(s90es::ByteView message) override;
    std::vector<s90es::Bytes> receive() override;
    std::uint64_t takeDroppedMessages();

private:
    std::unique_ptr<libremidi::midi_in> in_;
    std::unique_ptr<libremidi::midi_out> out_;
    static constexpr std::size_t kMaxQueuedMessages = 4096;
    std::mutex mutex_;
    std::vector<s90es::Bytes> queue_;
    std::uint64_t droppedMessages_ = 0;
};

// Porte ausiliarie (MIDI-10): una tastiera o un controller esterno in ingresso, un generatore
// esterno in uscita. Si aprono separatamente: ciascuna può mancare.
class LibremidiAux {
public:
    LibremidiAux();
    ~LibremidiAux();
    s90es::Message openIn(const std::string& name);   // "" chiude
    s90es::Message openOut(const std::string& name);  // "" chiude
    void close();
    bool inOpen() const { return bool(in_); }
    bool outOpen() const { return bool(out_); }
    s90es::Message send(s90es::ByteView message);
    std::vector<s90es::Bytes> receive();
    // Inoltro immediato dal thread di libremidi (21/12/2026): chi suona su una tastiera esterna non deve
    // aspettare il thread dell'interfaccia, che durante una rilettura può restare occupato per centinaia
    // di ms. Si chiama per ogni messaggio in arrivo, prima di metterlo in coda; true se l'uscita
    // ausiliaria (MIDI Thru) deve ricevere una copia. Si imposta con la porta chiusa.
    std::function<void(s90es::ByteView)> direct;
    std::atomic<bool> directThru{false};

private:
    std::unique_ptr<libremidi::midi_in> in_;
    std::unique_ptr<libremidi::midi_out> out_;
    std::mutex mutex_, outMutex_;
    std::vector<s90es::Bytes> queue_;
};
