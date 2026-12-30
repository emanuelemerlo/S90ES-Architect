// Simulatore dell'S90 ES (specifica 01, Test): un Transport che risponde come lo strumento.
//
// Serve ai test automatici e a provare l'applicazione senza lo strumento. Risponde
// all'Identity Request, alle Dump Request e riceve Bulk Dump e Parameter Change, con
// edit buffer e memoria utente. Si possono simulare spegnimento, Device Number diverso,
// risposte perse e checksum errati.
#pragma once

#include "s90es/midi.hpp"

#include <map>

namespace s90es::midi {

class Simulator : public Transport {
public:
    static constexpr const char* kPortName = "S90 ES Simulator";

    Simulator();

    // Transport
    std::vector<std::string> input_ports() override;
    std::vector<std::string> output_ports() override;
    Message open(const std::string& in, const std::string& out) override;
    void close() override;
    bool is_open() const override { return open_; }
    Message send(ByteView message) override;
    std::vector<Bytes> receive() override;

    // Comportamento simulato
    bool powered = true;            // spento: non risponde a nulla
    std::uint8_t device = 0;        // Device Number dello strumento; 16 = all
    int drop_identity = 0;          // ignora le prossime N Identity Request
    bool corrupt_checksum = false;  // risponde ai Dump Request con un checksum errato
    bool edit_buffer_any_mode = false;  // l'edit buffer risponde anche fuori dal suo modo (comportamento ipotizzato prima delle prove)
    int slow_polls = 0;             // risposte trattenute per questo numero di letture (risposta lenta)
    bool conform_on_store = false;  // come lo strumento: porta nei limiti gli effetti di ciò che memorizza
    bool late_dump = false;
    bool other_device_dump = false;  // la prossima risposta arriva con Device Number 6 (un altro strumento)
    bool corrupt_dump = false;      // alla prossima Dump Request un blocco arriva con il checksum sbagliato         // alla prossima Dump Request risponde prima con il dump di un'altra posizione
    bool unplugged = false;         // porte sparite: send fallisce

    // Stato interno, per i test
    Patch& edit_buffer(PatchKind k);
    std::optional<Patch> memory(std::uint8_t bank, std::uint8_t number) const;
    void set_memory(std::uint8_t bank, std::uint8_t number, const Patch& p);
    const std::vector<Bytes>& short_messages() const { return shorts_; }
    int writes() const { return writes_; }  // scritture complete nella memoria utente

private:
    static std::optional<PatchKind> kind_of_bank(std::uint8_t bank);
    Patch patch_at(std::uint8_t bank, std::uint8_t number);
    void reply_dump(std::uint8_t bank, std::uint8_t number);
    void bulk(const BulkDump& d);

    bool open_ = false;
    std::map<PatchKind, Patch> edit_;
    std::map<std::uint16_t, Patch> memory_;
    // Impostazioni di [UTILITY] (area System): blocchi 00 00 00, 00 20 00, 00 21 00, 00 22 00
    std::map<std::uint8_t, Bytes> system_;
public:
    const Bytes& system_block(std::uint8_t mid) { return system_[mid]; }
private:
    std::vector<Bytes> out_;
    std::vector<Bytes> shorts_;
    // Ricezione di un Bulk Dump tra header e footer
    std::optional<std::pair<std::uint8_t, std::uint8_t>> receiving_;
    std::optional<Patch> incoming_;
    int writes_ = 0;
    // Selezione come sullo strumento: Mode Change, Bank Select e Program Change caricano l'edit buffer
    int mode_ = 0;  // 0 Voice, 1 Performance, 3 Multi, 4 Master
    PatchKind voice_kind_ = PatchKind::NormalVoice;  // in VOICE: voce normale o drum kit scelto
    int msb_ = 63, lsb_ = 0;
    void program_change(int n);
};

}  // namespace s90es::midi
