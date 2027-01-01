// Riconoscimento dei file per contenuto (specifica 03, ARC-10...16) ed estrazione delle voci normali
// già convertite per l'S90 ES.
#pragma once

#include "s90es/convert.hpp"

#include <string>
#include <vector>

namespace s90es {

enum class Compatibility { NativeS90ES = 1, Adaptable = 2, NotCompatible = 3, Unknown = 4 };
const char* to_string(Compatibility c);

enum class FileFormat { Ysfc, EsAll, RackEs, ClassicEditor, SysEx, Other };

struct ExtractedVoice {
    std::string where;  // posizione nel file, per esempio "08:000"
    Patch voice;        // sempre in formato S90 ES
    ConversionReport conversion;
    bool converted = false;
};

struct FileInfo {
    FileFormat format = FileFormat::Other;
    Compatibility compat = Compatibility::Unknown;
    std::string model;        // "S90 ES", "Motif ES", "MO6/MO8", "Motif Rack ES", "S90"...
    Message note;             // motivo, se non compatibile o non riconosciuto (traducibile)
    std::vector<ExtractedVoice> voices;
};

// Analizza il contenuto; non solleva eccezioni: un file danneggiato risulta "non riconosciuto".
FileInfo analyze(ByteView file, const std::string& file_name = {});

}  // namespace s90es
