// Catalogo dei parametri dell'S90 ES come dati (docs/Catalogo, generato da tools/gen_params.py).
//
// Ogni parametro ha indirizzo (con il byte di istanza per Element, Drum Key, Part, Zone),
// dimensione, range, default, valori ammessi e la sezione in cui ES Tools lo mostrava.
// I parametri a due byte valgono (MSB << 7) | LSB, come le tabelle di valori di ES Tools.
#pragma once

#include "s90es/patch.hpp"
#include "s90es/sysex.hpp"

#include <climits>
#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace s90es::params {

enum class Area : std::uint8_t {
    System, ModeChange, PerformanceCommon, PerformancePart, PerformanceAudio, MultiCommon, MultiPart, MultiAudio,
    MasterCommon, MasterZone, VoiceCommon, VoiceElement, DrumCommon, DrumKey, PlgVoice
};
enum class Control : std::uint8_t { Value, List, Switch, Range, Text, Patch, Reserved };  // Reserved: byte fisso, non si mostra
enum class Status : std::uint8_t { Agreed, SingleSource, ToVerify };

inline constexpr int kNoDefault = INT_MIN;

struct Param {
    const char* id;        // indirizzo senza spazi, "41xx03"
    Area area;
    const char* group;     // area dettagliata, "Normal Voice Element: Filter"
    std::uint8_t hi, mid, lo;
    bool per_instance;     // il byte medio è l'istanza (Element, Key, Part, Zone)
    std::uint8_t size;
    int min, max, def;     // valori grezzi; def = kNoDefault se non noto
    int display_offset;    // valore mostrato = grezzo + offset (per esempio -64)
    const char* name;      // nome nell'interfaccia di ES Tools, o della Data List
    const char* datalist;  // nome nella Data List
    const char* section;   // sezione di ES Tools, "Voice:Elem:Filter"
    const char* table;     // tabella di valori, "" se nessuna
    Control control;
    Status status;         // concorde, fonte singola, da verificare
    const char* sources;   // "D", "E", "DE", "DEY"...
    std::uint16_t mask = 0;  // parametro dentro un byte di bit (Receive Switch, Transmit...): bit usati
    std::uint8_t shift = 0;  // posizione del primo bit
};

struct Value {
    int code;
    const char* label;
};

// Parametro di un tipo di effetto (effects_ES.xml di ES Tools): il «Parameter N» di un blocco
// Reverb, Chorus, Insertion o Master Effect cambia nome, intervallo e valori con il tipo scelto.
struct EffectParam {
    int index;             // 1-16
    const char* title;     // "Reverb Time"
    int size;
    int min, max;
    const char* table;     // tabella di valori, "" se nessuna
    const char* unit;      // "s", "ms", "Hz", "" ...
    bool insertion_only;   // solo quando il tipo è usato come Insertion (per esempio Dry/Wet)
    int offset;            // valore mostrato = (valore + offset) * multi / divide
    int multi;
    int divide;
};
struct EffectType {
    int code;              // valore del parametro Type (MSB << 7 | LSB)
    const char* name;
    int first, count;      // posizione in kFxParams
};

std::span<const Param> all();
const Param* find(std::string_view id);
std::vector<const Param*> by_area(Area a);
std::span<const Value> table(std::string_view name);

// Valori di istanza del byte medio: Element 0-3, Key 0x00-0x48, Part 0-3/0-15 + 0x60-0x62, Zone 0-3, Input 0x40-0x44.
std::vector<int> instances(Area a);
// Tipo di patch che contiene i parametri dell'area (nessuno per System e Mode Change).
std::optional<PatchKind> patch_kind(Area a);

Address address(const Param& p, int instance = 0);
// Posizione nei dati della patch, se il parametro ne fa parte.
std::optional<std::size_t> offset(const Param& p, int instance = 0);
int get(const Patch& patch, const Param& p, int instance = 0);
// Valore memorizzato all'indirizzo, intero (per i parametri a bit: tutto il byte)
int raw(const Patch& patch, const Param& p, int instance = 0);
// Byte da inviare con un Parameter Change per l'indirizzo del parametro, presi dalla patch
// (per i parametri a bit vanno inviati anche gli altri bit del byte)
Bytes stored(const Patch& patch, const Param& p, int instance = 0);
// Il parametro conta con queste impostazioni? Guadagni dell'EQ che il tipo scelto non usa: lo strumento
// li tiene a 0 (fuori intervallo) e l'editor non li mostra.
bool relevant(const Patch& patch, const Param& p, int instance = 0);
// Byte nascosto che contiene parametri a bit (il byte intero si copia così com'è)
bool has_bits(const Param& p);
void set(Patch& patch, const Param& p, int instance, int value);
// Byte del Parameter Change per il valore (1 o 2 byte, 7 bit ciascuno).
Bytes encode(const Param& p, int value);
// Valore di due byte da 4 bit ciascuno invece che da 7 (Detune delle parti)
bool nibbles(const Param& p);
// Primo e ultimo valore ammessi (dalla tabella, se c'è).
// Patch con i valori iniziali del catalogo (default noti; altrimenti il minimo se lo zero è fuori intervallo)
Patch default_patch(PatchKind k, const std::string& name);
// Valori fuori dall'intervallo del catalogo: un edit buffer vero non ne ha (o quasi); molti valori fuori
// intervallo indicano dati non inizializzati. examples: i primi, come «41xx0E Velocity Limit[0] = 0 (1…127)»
int count_out_of_range(const Patch& p, std::vector<std::string>* examples = nullptr, std::size_t max_examples = 6);
int minimum(const Param& p);
int maximum(const Param& p);
// Testo del valore per l'utente: voce della tabella, nota, pan, oppure numero con l'offset.
std::string display(const Param& p, int value);

// ---- Effetti ----
// Se p è il «Parameter N» di un blocco effetto: il parametro Type del blocco e N (1-16).
struct EffectSlot {
    const Param* type;
    int index;
    bool insertion;        // il blocco è un'Insertion o il Master Effect (tabelle INSFX_TYPES, MASTER_FX_TYPES)
};
std::optional<EffectSlot> effect_slot(const Param& p);
const EffectType* effect_type(int code);
// Descrizione del parametro N per il tipo, nullptr se quel tipo non lo usa
const EffectParam* effect_param(int type_code, int index, bool insertion);
// Testo del valore: voce della tabella, oppure numero con offset, moltiplicatore, divisore e unità
std::string effect_display(const EffectParam& e, int value);
// Effetti come li memorizza lo strumento: i «Parameter N» che il tipo non usa vanno a 0, quelli usati
// fuori intervallo al limite più vicino (prova del 23/12/2026: voce dal Catalogo, Warm Room con
// High/Low Ratio a 0 riletti a 1, Symphonic con Low/High Freq e Gain a 0 riletti al minimo).
// Restituisce quanti parametri ha cambiato; i tipi sconosciuti restano come sono.
int conform_effects(Patch& patch);

}  // namespace s90es::params
