// Ripristino dello strumento dopo un brano (MPL-21).
//
// Un file MIDI cambia i parametri delle parti del multi con i Control Change: volume, pan, mandate
// agli effetti, filtro, inviluppi, portamento, banco e programma, e con gli RPN. Lo strumento tiene
// questi valori anche dopo lo Stop. Reset All Controllers (Data List 3-2-2) rimette pitch bend,
// aftertouch, modulazione, espressione, controller assegnabili e pedali, ma esplicitamente NON
// volume, pan, Harmonic Content, tempi dell'inviluppo, Brightness, mandate, portamento, banco,
// programma e RPN: questi si rimettono con un Parameter Change della parte, presi dal multi com'era.
//
// Footprint annota che cosa il brano ha inviato; restore_plan dice che cosa rimandare.
#pragma once

#include "s90es/bytes.hpp"
#include "s90es/patch.hpp"
#include "s90es/sysex.hpp"

#include <array>
#include <bitset>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace s90es::smf {

class Footprint {
public:
    // Un messaggio inviato allo strumento dal brano (canale, RPN, SysEx)
    void note(ByteView m);
    void clear() { *this = Footprint{}; }
    bool empty() const;
    bool sysex() const { return sysex_; }
    int channels() const;  // canali che hanno ricevuto qualcosa

    struct Channel {
        std::bitset<128> cc;
        bool program = false;   // Program Change (con il Bank Select che lo precede)
        bool other = false;     // pitch bend o aftertouch: li rimette Reset All Controllers
        bool pb_range = false;  // RPN 0: Pitch Bend Sensitivity
        bool fine = false;      // RPN 1: Fine Tuning
        bool coarse = false;    // RPN 2: Coarse Tuning
        int rpn_msb = 127, rpn_lsb = 127;  // RPN scelto (127/127: nessuno, o NRPN)
        bool touched() const { return cc.any() || program || other || pb_range || fine || coarse; }
    };
    const Channel& channel(int ch) const { return ch_[std::size_t(ch & 0x0F)]; }

private:
    std::array<Channel, 16> ch_{};
    bool sysex_ = false;
};

struct RestorePlan {
    std::vector<Bytes> channel;                     // Reset All Controllers sui canali toccati
    std::vector<std::pair<Address, Bytes>> params;  // Parameter Change delle parti del multi
    bool full = false;   // il brano ha inviato SysEx: si rimanda il multi intero (poi i params)
    int parts = 0;       // parti del multi rimesse
    bool missing = false;  // servivano i valori del multi, ma non si conoscono
};

// multi: il multi com'era prima del brano (edit buffer), nullptr se non si conosce.
// silent: parti zittite nell'app (mute o fuori dal solo), che restano a volume 0.
RestorePlan restore_plan(const Footprint& f, const Patch* multi, const std::set<int>& silent = {});

}  // namespace s90es::smf
