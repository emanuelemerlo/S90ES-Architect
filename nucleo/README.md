# Nucleo C++20 (prima stesura)

Il nucleo della libreria: formati, protocollo e servizio MIDI dello Yamaha S90 ES.

Il nucleo contiene dominio, protocollo, formati, conversioni e servizio MIDI (`docs/Architettura/02_Architettura.md`, livelli 1, 2, 4 e 5). Usa solo la libreria standard C++20: niente Qt, niente API MIDI, niente sistema operativo. Così si compila e si testa da solo. Il trasporto MIDI del sistema (libremidi) sta nell'applicazione, in `app/`.

Clean room: il codice è scritto a partire dalla documentazione pubblica dello strumento (Owner's Manual, Data List) e dall'analisi dei file e del traffico MIDI, non dal codice di altri editor.

## Contenuto

| File | Cosa fa |
| --- | --- |
| `sysex.hpp` | Checksum Yamaha, Bulk Dump (Model ID `7F 01`), lettura e verifica dei messaggi, header e footer di Bulk Control |
| `patch.hpp` | Patch come sequenza di blocchi: layout di voce normale, drum kit, voce PLG, performance, multi e master; nome; conversione da e verso Bulk Dump |
| `ysfc.hpp` | File nativi Yamaha (`.S7x`, `.W7x`, `.M7A`): lettura, riscrittura identica, oggetti per tipo, sostituzione dei dati con nome allineato nell'indice e in `DROT` |
| `esall.hpp` | Total Library di ES Tools (`.all`): lettura, riscrittura identica, patch per posizione, commenti |
| `convert.hpp` | Conversione Motif ES/MO e Motif Rack ES → S90 ES, Element su waveform utente, impronta del suono, lettura dei file `.w9e` |
| `detect.hpp` | Riconoscimento dei file per contenuto, con le quattro classi della specifica 03 ed estrazione delle voci già convertite |
| `message.hpp` | Messaggi per l'utente come chiavi traducibili con argomenti (`ysfc.not_container`, `midi.timeout`…), testo inglese di riferimento; l'interfaccia li traduce |
| `midi.hpp` | Servizio MIDI (specifiche 01 e 11): stati Offline, Verifica, Online, Instabile; Identity Request; Dump Request con raccolta e verifica dei blocchi, timeout e nuovo tentativo; invio all'edit buffer; Store con rilettura di verifica; Parameter Change; *Lavora offline*; niente scritture in memoria con la comunicazione instabile, salvo forzatura |
| `catalog.hpp` | Catalogo suoni (specifica 03): categorie, impronte dei file, scansione ricorsiva con proposta per pacchetti e documenti, archivio con file identici salvati una volta, indice persistente in testo (`catalog.idx`), copie dello stesso suono, metadati dell'utente legati all'impronta, rilettura di una voce per l'ascolto, rimozione di un pacchetto |
| `library.hpp` | Total Library (specifica 02): banchi della Total Library S90 ES sopra il formato `.all`, modifiche con annulla e ripeti, dipendenze di performance e multi con riferimenti aggiornati su scambi e spostamenti, importazione di voci, trasferimenti di banchi e posizioni con lo strumento (lettura e scrittura verificata) |
| `params.hpp` | Catalogo dei parametri come dati (1.284 parametri, 94 tabelle di valori), generato da `tools/gen_params.py` a partire da `docs/Catalogo`: indirizzo, istanze, dimensione, range, default, offset di visualizzazione, valori, sezione, stato della verifica; lettura e scrittura nei dati di una patch, codifica del Parameter Change, testo dei valori (note come sullo strumento, pan, tabelle) |
| `simulator.hpp` | Simulatore dell'S90 ES: risponde all'Identity Request e alle Dump Request, riceve Bulk Dump e Parameter Change; simula spegnimento, Device Number diverso, risposte perse, checksum errati, porta scollegata |

## Compilare e provare

### Windows 11 · Visual Studio 2022

1. Installa Visual Studio 2022 con il carico di lavoro **Sviluppo di applicazioni desktop con C++** (comprende CMake).
2. *File → Apri → Cartella…* e scegli la cartella `nucleo`. Visual Studio legge `CMakePresets.json`.
3. Nella barra in alto scegli la configurazione **Windows · Visual Studio 2022 (x64)**, poi *Compila → Compila tutto*.
4. *Test → Esplora test* esegue `s90es_tests` sui file di `Example Files`.

Dal *Developer PowerShell for VS 2022*, in alternativa:

```
cd nucleo
cmake --preset vs2022
cmake --build --preset vs2022-debug
ctest --preset vs2022-debug
build\vs2022\Debug\s90es-tool.exe scan "..\Example Files"
```

### Linux o macOS

```
cd nucleo
cmake --preset ninja-debug
cmake --build --preset ninja-debug
ctest --preset ninja-debug
build/ninja-debug/s90es-tool info "../Example Files/FilippoPooh.S7A"
```

Con MSVC i sorgenti si compilano con `/utf-8`, perché contengono stringhe in italiano senza BOM.

## Verifiche

`s90es_midi_tests`: 69 verifiche del servizio MIDI con il simulatore (collegamento, strumento spento e riacceso, risposte perse, richieste di tutti i tipi di patch, checksum errato, Device Number diverso, invio, Store con verifica, Parameter Change, *Lavora offline*, comunicazione instabile con e senza forzatura, porta scollegata). Il tempo è simulato: girano in un attimo e non servono file esterni.

`s90es_params_tests`: 29 verifiche del catalogo dei parametri: ogni parametro di voci, drum kit, parti e zone trova il suo posto nei dati per ogni istanza; codifica e testi dei valori; su 768 voci native reali i valori stanno nel range dichiarato (348 eccezioni su 423.168, quasi tutte Low Gain e Hi Gain dell'EQ degli Element, da verificare); ogni Parameter Change degli Element arriva nello stesso punto dei dati nel simulatore.

`s90es_library_tests`: 49 verifiche della Total Library: `.all` riscritto identico, modifica e annulla che tornano al file originale, dipendenze, scambio e spostamento con riferimenti aggiornati, incolla, importazione, trasferimenti con il simulatore, annullamento, strumento non disponibile.

`s90es_catalog_tests`: 235 verifiche del Catalogo suoni sui file di esempio: 75 file di suoni (40 nativi, 35 adattabili) con 19.200 voci, 17.287 non vuote e 4.066 suoni diversi; pacchetti attesi; annullamento; importazione, rilettura dall'archivio identica, metadati persistenti, seconda importazione senza duplicati, rimozione.

`s90es_tests`: 51 verifiche sui file di esempio, descritte qui sotto.

### Verifiche sui file (51, tutte superate)

Ogni test confronta il nucleo con un risultato già ottenuto nella Fase 1.

- **Riscrittura identica:** 73 file YSFC su 73 e i 3 `.all`, byte per byte. I file di campioni (tipo `SAMPLE`) hanno un'altra struttura e non sono letti.
- **Patch e Bulk Dump:** le 1.440 patch dei `.all` (voci, drum kit, voci PLG) si ricostruiscono identiche, checksum compresi.
- **Stessa modifica di ES Tools:** cambiando nome e commento della prima voce di `FOLKIII 30U1.all` si ottiene esattamente il file modificato con ES Tools.
- **Stessi dati in due formati:** `FOLKIII.S7E` e `FOLKIII 30U1.all` contengono le stesse 256 voci, 32 drum kit e 192 voci PLG.
- **Rinomina in un file YSFC:** il nome cambia nei dati, nell'indice e in `DROT`, e il file resta leggibile.
- **Layout di performance, multi e master:** le dimensioni (811, 1.507, 83 byte) e i nomi coincidono con i record di `FilippoPooh.S7A`. I confini interni dei blocchi vanno ancora confermati con un Bulk Dump reale.
- **Conversioni:** stessi risultati del prototipo (spec 03). Motif ES 256/256 (Air, Orchestr'ale), Mystic Spheres 255/256, MO 256/256, Rack ES 256, 256, 249 e 127.
- **Riconoscimento:** classificazione identica al prototipo Python su tutti i 212 file; 17.287 voci, 4.066 suoni distinti.

Compilato senza avvisi con GCC 13 e Clang 18; nessun errore con AddressSanitizer e UndefinedBehaviorSanitizer.

## Prossimi passi

1. Catalogo dei parametri come dato (lettura di valori, range, default) e accesso ai parametri della patch per indirizzo.
2. Dipendenze tra patch (spec 02, LIB-30) e impronte di drum kit e voci PLG.
3. Scrittura di un `.all` a partire da patch di file diversi (librerie personali, spec 03).
4. Porte ausiliarie e MIDI Thru (MIDI-10), rete di sicurezza alla riconnessione (MIDI-13), aggiornamento dei nomi dei banchi utente (MIDI-08).
