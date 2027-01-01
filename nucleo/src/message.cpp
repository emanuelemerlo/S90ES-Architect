#include "s90es/message.hpp"

#include <map>

namespace s90es {

namespace {

const std::map<std::string, const char*>& catalogue() {
    static const std::map<std::string, const char*> m = {
        // Dati e file
        {"data.read_past_end", "Read past the end of the data"},
        {"file.cannot_open", "Cannot open {0}"},
        {"file.cannot_write", "Cannot write {0}"},
        // SysEx e patch
        {"sysex.block_too_large", "Block too large for a Bulk Dump"},
        {"sysex.stray_byte", "Byte outside a SysEx message"},
        {"smf.bad_data", "A MIDI event has a status byte where a data value belongs: the file is damaged"},
        {"midi.bad_target", "That position of the instrument does not hold this kind of sound: nothing written"},
        {"sysex.not_7bit", "Data with values above 127: they cannot go in a SysEx message (damaged file?)"},
        {"sysex.unterminated", "SysEx message not terminated"},
        {"patch.wrong_size", "Wrong size for {0}: {1} bytes"},
        {"patch.block_count", "The number of blocks differs from the layout"},
        {"patch.bad_dump", "Invalid Bulk Dump (block {0})"},
        {"patch.block_mismatch", "Block {0} differs from the layout"},
        // YSFC
        {"ysfc.not_container", "Not a YSFC container"},
        {"ysfc.sample_file", "Sample file: structure not handled"},
        {"ysfc.dir_fill", "YSFC directory with uneven filler"},
        {"ysfc.not_contiguous", "YSFC chunks not contiguous ({0})"},
        {"ysfc.dir_unordered", "YSFC directory not in order"},
        {"ysfc.bad_chunk", "Invalid chunk: {0}"},
        {"ysfc.too_many_chunks", "Too many chunks for the YSFC directory"},
        {"ysfc.data_past_end", "Data past the end of chunk D{0}"},
        {"ysfc.size_mismatch", "Size differs from the object's"},
        {"ysfc.object_size", "Object of {0} bytes, {1} expected"},
        {"ysfc.incomplete_banks", "Every position of the user banks is needed to write the file"},
        // .all di ES Tools
        {"esall.mfc_past_end", "MFC string past the end of the file"},
        {"esall.mfc_truncated", "MFC string truncated"},
        {"esall.bank_truncated", "Bank header truncated"},
        {"esall.slot_count", "Implausible number of slots"},
        {"esall.slot_truncated", "Slot truncated"},
        {"esall.slot_not_sysex", "Slot that does not contain SysEx"},
        {"esall.no_slot", "No such slot"},
        {"esall.kind_mismatch", "Patch type differs from the bank's"},
        // Conversioni
        {"convert.motif_es_size", "A Motif ES voice must be 948 bytes"},
        {"convert.rack_es_size", "A Motif Rack ES voice must be 952 bytes"},
        {"convert.not_rack_es", "Not a Motif Rack ES editor file"},
        {"convert.s90_size", "Wrong size for an S90, Motif or Motif Rack voice, drum kit or PLG voice"},
        {"convert.s90_file", "Not an S90, Motif or Motif Rack file"},
        // Riconoscimento dei file
        {"detect.other_model", "{0} model, different voice format"},
        {"detect.samples", "Audio samples: the S90 ES has no sample memory"},
        {"detect.unhandled_type", "{0} {1}: data not handled by the application"},
        {"detect.voice_size", "Voice of {0} bytes"},
        {"detect.empty", "Empty file"},
        {"detect.xs_xf", "Motif XS/XF format: not convertible, the hardware is too different"},
        {"detect.no_voices", "{0} file without readable voices"},
        {"detect.logic_project", "Emagic Logic project, not a sound library"},
        {"detect.sequencer", "Sequencer file (probably Emagic Logic)"},
        {"detect.plg150an_editor", "PLG150-AN editor file"},
        {"detect.total_library_of", "Total Library of {0}"},
        {"detect.sysex_plg150an", "PLG150-AN SysEx (Model ID 5C): PLG voices to be evaluated"},
        {"detect.sysex_s90es", "S90 ES SysEx (Bulk Dump)"},
        {"detect.sysex_yamaha_other", "Yamaha SysEx for another model"},
        {"detect.sysex_other_maker", "SysEx from another manufacturer"},
        {"detect.mix_sequencer", "Sequencer .mix file (same package as the Logic files), not a library"},
        {"detect.kind_midi", "MIDI file"},
        {"detect.kind_audio", "Audio file"},
        {"detect.kind_document", "Document"},
        {"detect.kind_text", "Text"},
        {"detect.kind_image", "Image"},
        {"detect.kind_archive", "Archive"},
        {"detect.kind_program", "Program"},
        {"detect.unknown", "Unknown format"},
        {"detect.damaged", "Damaged or invalid file"},
        // Catalogo suoni
        {"catalog.too_large", "File too large to read ({0} MB)"},
        {"catalog.bad_index", "The catalogue index is damaged"},
        // File MIDI
        {"smf.not_midi", "Not a standard MIDI file"},
        {"smf.truncated", "MIDI file truncated"},
        {"smf.bad_length", "Invalid length in the MIDI file"},
        {"smf.smpte", "MIDI files with SMPTE time are not supported"},
        {"smf.format2", "MIDI files of type 2 are not supported"},
        {"smf.running_status", "MIDI data without status byte"},
        // Servizio MIDI
        {"midi.port_unavailable", "The port {0} is not available"},
        {"midi.port_busy", "The port {0} is used by another program"},
        {"midi.no_reply", "No reply from the instrument"},
        {"midi.other_instrument", "A different instrument replied (manufacturer {0}, family {1})"},
        {"midi.connected", "Connected: an S90 ES replies"},
        {"midi.timeout", "The instrument did not reply in time ({0})"},
        {"midi.bad_checksum", "Data received with a wrong checksum"},
        {"midi.incomplete", "Incomplete data received"},
        {"midi.offline", "The instrument must be connected"},
        {"midi.working_offline", "You chose to work offline"},
        {"midi.unstable_no_write", "Unstable communication: writing to the instrument's memory is off"},
        {"midi.busy", "Another transfer is in progress"},
        {"midi.playback", "The MIDI player is playing: stop it first"},
        {"midi.cancelled", "Operation cancelled"},
        {"midi.verify_failed", "Written, but the data read back differ: check the instrument"},
        {"midi.not_found", "No S90 ES found on the MIDI ports"},
    };
    return m;
}

}  // namespace

const char* english_template(const std::string& key) {
    auto it = catalogue().find(key);
    return it == catalogue().end() ? key.c_str() : it->second;
}

std::string format_template(const std::string& t, const std::vector<std::string>& args) {
    std::string out;
    for (std::size_t i = 0; i < t.size(); ++i) {
        if (t[i] == '{') {
            auto j = t.find('}', i);
            if (j != std::string::npos && j > i + 1) {
                bool digits = true;
                for (auto k = i + 1; k < j; ++k) digits = digits && t[k] >= '0' && t[k] <= '9';
                if (digits) {
                    auto n = std::stoul(t.substr(i + 1, j - i - 1));
                    if (n < args.size()) out += args[n];
                    i = j;
                    continue;
                }
            }
        }
        out += t[i];
    }
    return out;
}

std::string english(const Message& m) {
    if (m.empty()) return {};
    std::string s = format_template(english_template(m.key), m.args);
    if (m.cause) s += ": " + english(*m.cause);
    return s;
}

std::vector<std::string> message_keys() {
    std::vector<std::string> k;
    for (const auto& [key, _] : catalogue()) k.push_back(key);
    return k;
}

}  // namespace s90es
