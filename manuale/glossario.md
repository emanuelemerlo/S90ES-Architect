# Glossario

**A/B**
:   Due fotografie dei valori di un suono nell'editor, per confrontare due versioni.

**Adattato**
:   Un suono del Catalogo che viene da un altro modello della famiglia (per esempio il Motif ES) ed è stato convertito per l'S90 ES.

**Bank Select**
:   Messaggio MIDI (controller 0 e 32, MSB e LSB) che sceglie il banco; il Program Change che segue sceglie il programma nel banco. Per esempio USER1 è MSB 63, LSB 8.

**Bulk Dump**
:   Un blocco di dati di sistema (SysEx) che contiene un suono o una parte di esso. Lo strumento lo manda quando riceve una *Dump Request*; l'app lo manda per l'invio all'edit buffer, lo Store e la trasmissione.

**Chain**
:   Nel modo Sequence Play dello strumento, l'elenco dei brani da suonare in ordine, ognuno con il suo Multi. Nell'app corrisponde alla [scaletta](player.md#la-scaletta).

**Copia dello strumento**
:   La memoria USER dell'S90 ES come l'app l'ha vista l'ultima volta, conservata nel file `strumento.all` e ricaricata a ogni avvio.

**Device Number**
:   Numero (1–16) che identifica lo strumento nei messaggi di sistema. App e strumento devono usare lo stesso.

**Drum Kit**
:   Una batteria: ogni tasto ha la sua onda e le sue impostazioni.

**Dump Request**
:   Richiesta dell'app allo strumento di mandare un Bulk Dump (l'edit buffer o una posizione della memoria).

**Edit buffer**
:   Il suono in modifica nello strumento in quel momento, per il modo scelto. Quello che arriva nell'edit buffer si sente ma non resta: per conservarlo serve lo Store.

**Element**
:   Uno dei quattro componenti di una voce: onda, intonazione, filtro, ampiezza, LFO ed EQ propri.

**Format 0, Format 1**
:   I due tipi di file MIDI: tutto in una traccia (0) o una traccia per parte (1). Il Sequence Play dell'S90 ES legge solo il Format 0.

**GM, GM System On**
:   General MIDI: un insieme standard di 128 suoni e di regole. *GM System On* è il messaggio che mette lo strumento in modalità GM, con le parti 1–16 sui canali 1–16.

**Identity Request, Identity Reply**
:   La domanda «chi sei?» e la risposta dello strumento, con costruttore, modello e versione. L'app la usa per riconoscere l'S90 ES.

**Libreria (.s90es, .all)**
:   Un file con una memoria USER completa (voci, drum kit, PLG, performance, multi, master). `.s90es` è il formato dell'app; `.all` è la «Total Library» di ES Tools, con lo stesso contenuto.

**.S7A, .S7V, .S7E**
:   I file che l'S90 ES salva e carica da una penna USB: All (tutta la memoria e le impostazioni), All Voice (le voci) e il file del Voice Editor Yamaha.

**MIDI Clock**
:   Impulsi di tempo (24 per semiminima) con Start, Continue e Stop, che fanno seguire il tempo ad altri strumenti, per esempio all'arpeggio dell'S90 ES.

**Master**
:   Un programma che richiama una voce, una performance o un multi e può dividere la tastiera in 4 zone.

**Multi**
:   16 parti su 16 canali, per suonare brani a più parti.

**Parameter Change**
:   Messaggio di sistema che cambia un solo parametro dello strumento. L'app lo usa con **Dal vivo**.

**Parameter Request**
:   Richiesta del valore di un solo parametro. L'app la usa per sapere se l'arpeggio è acceso.

**Performance**
:   Fino a 4 voci suonate insieme o divise sulla tastiera.

**PLG (schede Plug-in)**
:   Schede opzionali che si installano nello strumento e aggiungono suoni e banchi.

**Program Change**
:   Messaggio MIDI che sceglie un programma (da 1 a 128) nel banco scelto.

**PRESET, USER**
:   Le memorie di fabbrica (solo lettura) e le tue (scrivibili).

**Sequence Play**
:   Il modo dello strumento che suona file MIDI da una penna USB.

**Store**
:   La scrittura di un suono in una posizione della memoria USER dello strumento.

**SysEx (System Exclusive)**
:   I messaggi MIDI propri di un costruttore. Per l'S90 ES: Bulk Dump, Dump Request, Parameter Change, cambio di modo.

**Voice**
:   Un suono, fatto da 1 a 4 Element.
