// Messaggi per l'utente in forma traducibile.
//
// Il nucleo non contiene testi nella lingua dell'utente: ogni messaggio è una chiave stabile
// (per esempio "ysfc.not_container") con argomenti. L'interfaccia traduce la chiave con i propri
// cataloghi (Qt Linguist); english() dà il testo inglese di riferimento, usato da strumenti e log.
#pragma once

#include <memory>
#include <string>
#include <vector>

namespace s90es {

struct Message {
    std::string key;                      // chiave stabile, vuota se non c'è messaggio
    std::vector<std::string> args;        // argomenti {0}, {1}, ...
    std::shared_ptr<const Message> cause;  // messaggio che ha causato questo, se c'è

    bool empty() const { return key.empty(); }
};

template <class... A>
Message msg(std::string key, A&&... a) {
    return Message{std::move(key), {std::string(std::forward<A>(a))...}, nullptr};
}

// Modello inglese della chiave, con i segnaposto {0}, {1}...; la chiave stessa se è sconosciuta.
const char* english_template(const std::string& key);
// Testo inglese completo, causa compresa.
std::string english(const Message& m);
// Sostituisce {0}, {1}... in un modello qualsiasi (anche tradotto).
std::string format_template(const std::string& tmpl, const std::vector<std::string>& args);
// Tutte le chiavi note, per verificare che i cataloghi di traduzione siano completi.
std::vector<std::string> message_keys();

}  // namespace s90es
