# Note di rilascio

## 0.48
- **Finestre in primo piano più riconoscibili**: la pagina dietro si scurisce, la finestra ha un fondo un po' più chiaro, un bordo netto e un'ombra morbida.
- **Informazioni rinnovata**: fascia con il marchio, versione e licenza; dedica, compatibilità e riconoscimenti a sinistra; le funzioni in schede con icona a destra; margini più ampi.
- **Impostazioni dello strumento**: righe e comandi più alti quando lo spazio c'è (fino alla misura di un dito), sempre senza scorrere.
- **Menu ⚙**: largo quanto serve, tasti rapidi a destra; nuovi tasti Ctrl+, (impostazioni), Ctrl+U (strumento), Ctrl+Maiusc+M (collegamento MIDI) e Ctrl+1…5 per le schede (Cmd su macOS).
- **Editor più ordinato**: i comandi in alto a gruppi come nel Librarian (patch; strumento con Leggi, Invia, Dal vivo e Store; libreria; annulla, A/B e Reset). Nel riquadro Element copia, incolla e scambia stanno su una riga, e il suggerimento Ctrl+clic / Maiusc+clic è sui pulsanti 1–4.
- **Licenza**: PolyForm Noncommercial 1.0.0, mostrata una volta al primo avvio («Ho capito»), nella schermata iniziale e in Informazioni con il testo completo.
- **Repository ufficiale** github.com/emanuelemerlo/S90ES-Architect: in Informazioni, nell'avviso di licenza, nella schermata iniziale e nel menu ⚙.
- **Segnala un problema…** (menu ⚙ e Informazioni): descrizione, passi e attese; versione, sistema e ultime righe del log si aggiungono da sole. Apre la issue su GitHub già compilata (serve un account GitHub) oppure copia la segnalazione; la cartella dei log è a un clic.
- **Informazioni**: al posto delle novità, il riassunto di che cosa fa l'app, con i collegamenti a progetto, manuale, licenza e segnalazioni.

## 0.47
- **Modifiche non salvate**: un pallino arancione accanto al nome della libreria (al posto dell'asterisco), con il suggerimento «Modifiche non ancora salvate».
- **Librarian**: **Deseleziona tutto** (anche Esc) accanto a Seleziona tutto; i gruppi di comandi senza titolo, per occupare meno spazio.
- **Editor**: le pagine comuni e quelle di Element / Tasto / Parte / Zona in due riquadri separati; nomi chiari delle pagine (Generale, Arpeggio, Intonazione, Volume e inviluppo…) con accanto il nome dello strumento (GENERAL, ARP, PITCH, AMP…).
- **Catalogo Suoni**: «Legni» al posto di «Ance / canne» per la categoria Rp; via la casella «non compilata» dalle sottocategorie (quei suoni si vedono sempre con la loro categoria); il nome con le maiuscole.
- **Tastiera**: tolta la striscia sul bordo inferiore dei tasti bianchi.
- **Formato delle librerie `.s90es`** («Libreria S90ES Architect»): stesso contenuto del `.all` di ES Tools, che resta a scelta. Le librerie nuove vanno nella **cartella delle librerie** (Documenti/S90ES Architect/Librerie); **Apri…** ne mostra l'elenco, **Sfoglia…** apre ogni altro file.
- **File dello strumento in Apri e Salva con nome**: `.S7A` (tutto), `.S7V` e `.S7E` (solo voci) si aprono come librerie e restano legati al loro file; Salva li riscrive nello stesso formato. Il nome per lo strumento sta in 8 caratteri. Per il `.S7A` sistema, arpeggi e catena vengono da un file All del tuo strumento. «Salva per lo strumento (USB)» non serve più; «Importa voci» diventa **Aggiungi voci da un file…**.
- **Nome delle librerie**: chiesto alla creazione, si cambia con un clic sul nome (anche il file); `*` per le modifiche non salvate; alla chiusura dell'app si chiede per ogni libreria modificata.
- **Copia di recupero** ogni minuto delle librerie modificate: dopo una chiusura anomala l'app propone di riaprirle.
- **Librarian, comandi a gruppi**: Suono e strumento, Selezione, Modifica, Ordine; Annulla e Ripeti accanto alla ricerca.
- **Catalogo, Aggiungi a una libreria**: griglia del banco con le posizioni libere in verde (anche *Init Voice*), dove va ogni suono, partenza da toccare, «Di seguito, sostituendo» a scelta, conferma prima di sostituire, libreria attiva segnata.

## 0.46
- **Revisione del codice (Emanuele)**: MIDI Clock fino alla fine del brano, ultimo evento del brano sempre suonato, niente letture e scritture dello strumento durante la riproduzione, riproduzione ferma se l'uscita MIDI cade, spostamento del catalogo annullabile e sicuro, controlli più severi sui file YSFC e SMF malformati, coda d'ingresso MIDI limitata.
- **Ritocchi alla revisione**: senza strumento collegato la riproduzione va avanti senza suono, come annunciato; un Play chiesto mentre è in corso una breve operazione MIDI aspetta fino a 3 secondi invece di essere rifiutato (anche il Play automatico della scaletta); un trasferimento del Librarian chiesto durante la riproduzione si ferma con «Il MIDI Player sta suonando: prima fermalo» invece di restare in attesa; una connessione instabile che torna stabile non fa più rileggere l'editor.
- **Librarian, Ascolta**: il pulsante ha la stessa larghezza quando diventa **Stop**, così la fila dei comandi non si riordina più durante l'ascolto.
- **Impostazioni dello strumento: Annulla e Ripeti** (anche Ctrl+Z e Ctrl+Y), con l'invio allo strumento; ogni impostazione spiega che cosa fa nel suggerimento sul nome.
- **Impostazioni dello strumento più compatte**: la finestra occupa quasi tutto lo schermo e mostra tutte le sezioni insieme, in colonne (su un 1080p senza scorrere); righe più basse, il valore accanto al suo comando, i canali «off» visibili nella tendina. I pulsanti in alto mostrano una sezione sola.
- **Salva per lo strumento (USB)** nel Librarian: le voci utente della libreria (USER1, USER2, drum kit, PLG) in un file `.S7V` (All Voice) o `.S7E` (Voice Editor) che l'S90 ES carica da una penna USB con FILE › LOAD. Le posizioni vuote ricevono una voce iniziale. Il formato è ricostruito dai file Yamaha (gli esempi S90 ES rifatti da zero risultano identici byte per byte) ma va ancora provato sullo strumento: prima salva le tue voci con FILE › SAVE. Performance, multi e master arriveranno con il file All (`.S7A`).

## 0.45
- **Mixer di Performance e Multi su schermi bassi** (1080p con ridimensionamento di Windows): quando l'altezza non basta le strisce diventano compatte (Voce…, M e S sulla stessa riga, Pan, Rev e Cho su una riga ciascuno, fader più corto; banco e numero nel suggerimento sul nome); se non basta ancora, la riga scorre anche in verticale (rotella; con le strisce più larghe della finestra, Maiusc+rotella).
- **Manuale dall'app**: ⚙ › **Manuale** o **F1** aprono la pagina del manuale della scheda in uso (Tastiera, Editor, Librarian, Catalogo suoni, MIDI Player; dalle impostazioni, la loro pagina). Si apre la copia installata con l'app, se c'è, altrimenti il manuale online.
- **Slider del pannello**: di nuovo pieni anche quando l'app non ne conosce ancora il valore (attenuati sembravano un difetto); il valore non noto ha la riga centrale grigia invece che bianca.
- **Voce di una parte che non cambiava** (Performance, Multi, zone del Master): banco e numero ora partono come tre Parameter Change separati; in un solo messaggio lo strumento prendeva solo il primo e la parte restava con la voce di prima.
- **Mute e Solo del mixer**: rileggendo la stessa performance o lo stesso multi dallo strumento, le parti zittite restano mute con il loro volume vero; prima il volume 0 dell'ascolto diventava quello della performance.
- **Voice Copier**: scegliendo una voce **Copia** si abilita (prima restava spento); doppio clic su una voce la copia subito.
- **Ascolta nel Librarian** suona davvero: il suono va nell'edit buffer e l'app suona una frase adatta alla categoria (una melodia di pubblico dominio per pianoforte e organo, accordi per la chitarra, accordi lunghi per archi e pad, un giro di basso, un ritmo per i drum kit, basso + accordi + melodia per performance e multi). Se lo strumento è in un altro modo, prima sceglie il primo programma del tipo giusto. **Ferma** la interrompe.
- **Allineamento**: l'app prova l'edit buffer del Multi prima di quello della voce, così anche all'avvio con lo strumento già in MULTI riconosce il modo giusto.
- **s90es-probe 2.7**: nella fase G **r** rifà la prova precedente, e Invio da solo non vale più come «salta»; istruzioni più precise per Voice Copier e GM Reset.

## 0.44
- **Impostazioni dello strumento (UTILITY)**: il tasto [UTILITY] del pannello e ⚙ › Impostazioni dello strumento aprono le impostazioni generali dell'S90 ES, lette dallo strumento: Generali, MIDI, Controller, Master EQ ed effetto. Ogni modifica parte subito; quelle che possono interrompere il collegamento o zittire la tastiera chiedono conferma. Per conservarle dopo lo spegnimento serve [STORE] in UTILITY sullo strumento. Da verificare con lo strumento (s90es-probe 2.6, prove H1 e H2).
- La lettura delle impostazioni non disturba le altre letture: i blocchi dell'area System vanno al pannello anche mentre l'app legge un suono.

## 0.43
- **Librarian dall'ultima lettura**: all'avvio il Librarian apre la copia della memoria dello strumento (linguetta **Strumento (ultima lettura)**, con la data), invece di una libreria vuota. **Verifica con lo strumento** rilegge la memoria e aggiorna solo le posizioni cambiate. Si può tornare alla libreria vuota o all'ultima libreria dal menu ⋯ › All'avvio.
- Una lettura della memoria partita mentre l'app finiva un'altra operazione (per esempio l'allineamento) dava centinaia di errori «C'è già un trasferimento in corso»: ora aspetta il suo turno.
- **Multi dal MIDI Player**: dopo «GM (Multi, GM System On)» o un Multi USER l'app legge l'edit buffer del Multi. In MULTI lo strumento risponde anche alla richiesta della voce (la voce della parte 1) e l'app credeva di essere in VOICE, con il nome sbagliato sul display.
- **UTILITY**: non resta più «Lettura dallo strumento…» per sempre; il display mostra «Impostazioni dello strumento». I testi lunghi del display si rimpiccioliscono invece di uscire dal vetro.
- **Modo EDIT dal pannello**: il primo parametro della pagina è subito scelto (nome e valore sul display) e il messaggio spiega frecce, data dial, F1–F6 e COMPARE. Corretto il nome dell'editor per Multi e Master.
- **Slider del pannello**: un cursore di cui l'app non conosce ancora il valore è attenuato, e il suggerimento spiega che gli slider dello strumento non sono motorizzati. MASTER VOLUME è sempre attenuato.
- **Editor Multi › Voice** (e Store, Aggiungi alla libreria, Copia una performance): il campo del numero non è più nero e tagliato.

## 0.42
- **Voce di una parte** (Performance e Multi): **Voce…** sotto il nome di ogni parte nel mixer, e **Scegli…** accanto a banco e numero nella pagina VOICE della parte (anche per le zone del Master). Si apre la griglia dei suoni con categorie, ricerca e preferiti; con **Dal vivo** la parte cambia subito sullo strumento.
- **LED delle parti nel mixer**: si accende quando la parte riceve note sul suo canale (MIDI Player, tastiera dell'app, controller esterno o tastiera dello strumento).
- **LED del pannello** nei due colori dello strumento: verdi i modi, i banchi, i gruppi e le funzioni dei control slider; arancioni MASTER, UTILITY, FILE, EDIT, JOB, STORE, REMOTE, EFFECT BYPASS, ARPEGGIO, CATEGORY SEARCH, TRACK SELECT, MUTE/SOLO e i tasti 1–16.
- **Avvio più rapido**: le pagine degli editor, del Librarian, del Catalogo e del Player si creano poco dopo la comparsa della finestra, o al primo clic sulla loro scheda. Il log ha i tempi di avvio più dettagliati.
- **Editor e strumento**: se cambi voce sullo strumento mentre l'editor ha modifiche (o una voce della libreria), l'editor tiene il tuo lavoro e l'intestazione torna a «valori dell'applicazione, non ancora sullo strumento»: **Invia** lo rimette nell'edit buffer.
- **s90es-probe 2.5**: la prova F2 (Store di prova) non legge più l'edit buffer della voce: con un Drum Kit selezionato quella lettura scadeva e faceva rifiutare lo Store.

## 0.41
- **Leggibilità**: i testi secondari (grigi) sono più chiari e le scritte più piccole crescono di un punto in tutta l'app: il grigio su grigio era poco leggibile.
- **Dimensione dell'interfaccia** (Impostazioni › **Dimensione**): **Automatica** secondo lo schermo (su un 4K con Windows al 100% l'app parte al 150%) oppure da 100% a 250%. Vale dal prossimo avvio; **Riavvia ora** chiude l'app come sempre (con la domanda sulle modifiche non salvate) e la riapre.
- **Avvio in primo piano**: aperta da un altro programma (per esempio VS Code), la finestra non resta più dietro. Il log registra i tempi di avvio (`startup.phase`) e la dimensione scelta (`ui.scale`).
- **Menu ⚙ più semplice**: solo Impostazioni, Collegamento MIDI e Informazioni. La lingua e la lente non si cambiano più da lì (si cambiavano per sbaglio): la lingua è nelle Impostazioni, la lente nelle Impostazioni e sotto il pannello. Nelle Impostazioni la voce si chiama **Lente** e non si sovrappone più alla casella.
- Per chi sviluppa: in VS Code la configurazione di debug predefinita carica solo i simboli dell'app, molto più rapida; quella con tutti i simboli resta disponibile.

## 0.40
- **Marchio S90ES ARCHITECT**: ARCHITECT è il nome del prodotto, non più un sottotitolo. Sta subito sotto la firma S90ES, largo quanto lei, più grande e marcato; l'onda passa sotto il nome intero invece di separare le due parole. Lo stesso marchio è nella finestra Informazioni e nella barra in alto, accanto alle schede (in linea, con il simbolo).
- **Icone** del set S90 ES, ora attive di serie (Impostazioni › Icone › **Mostra le icone**): oltre alle schede e agli editor, sui comandi principali (Leggi dallo strumento, Scegli una voce, Invia, Salva nella libreria, Fotografa A/B, **Store**, Importa, Ricevi, Trasmetti, Ascolta, Dal buffer di edit, Doppioni, Salva per lo strumento) e nell'indicatore del collegamento (porta MIDI o simulatore).
- **Scelta dei suoni dal data dial**: filtro per **categoria** (Ap, Kb, Or…, con il nome esteso nel suggerimento) e scelta di dove cercare: **in questo banco** i suoni che non corrispondono si attenuano restando al loro posto; **in tutti i banchi** si vedono solo i suoni trovati, con il banco davanti al codice. Categoria e ricerca valgono anche nei preferiti.
- **Tutti i banchi senza filtri** mostra tutti i suoni (prima la finestra restava vuota), con il numero dei suoni in alto. Quando i suoni non stanno tutti nella finestra le righe si fanno più basse, si vede la barra di scorrimento e in basso compare **Altri sotto: scorri ▾** (un clic scorre di una pagina); vale anche per la griglia di un banco su finestre piccole.

## 0.39
- **Icone nelle schede**, in prova: Impostazioni › Schede › **Mostra le icone** (spenta di serie). Un'icona accanto al nome di ogni scheda (Tastiera, Editor, Librarian, Catalogo, MIDI Player) e di ogni editor (Voice, Drum Kit, Performance, Master, Multi). In modalità touch l'icona sta sopra il nome, più grande, come sul tablet.
- **Schermata di avvio**: una luce passa sul logo da sinistra a destra; il nome dell'autore ora è ben leggibile, in bianco caldo e su una riga propria sopra la versione. La 0.39.2 su Windows poteva bloccare la schermata di avvio (il riflesso era ridisegnato a ogni fotogramma): ora la luce è fatta di sole bande sfumate, il logo non scivola più mentre compare «ARCHITECT» e in ogni caso la schermata si chiude da sola dopo 7 secondi.
- **Cambio di modo dall'app**: il pannello non mostra più l'ultimo programma che l'app ricordava per quel modo (era un'altra selezione, senza motivo apparente). Mostra «Lettura dallo strumento…» finché lo strumento non dice che cosa ha scelto, poi il programma vero; se la lettura non riesce lo dice. Offline resta il programma ricordato.
- **Informazioni** su due colonne, con una dedica dell'autore: a sinistra chi è l'app, sempre visibile; a destra le note di rilascio, che scorrono da sole.
- **Impostazioni** su due colonne (Interfaccia ed Editor, Catalogo e Log): non serve più scorrere. Su schermi stretti tornano a una colonna.

## 0.38
- MIDI Player, funzioni riprese dal JD-Xi Alchemist:
  - **Ignora i cambi di programma del file** (Bank Select e Program Change) e **ignora volume, pan e mandate effetti**: il brano suona sulle voci e sul mix del Multi. Il primo è attivo da solo quando scegli un Multi USER; la scaletta ricorda le due scelte per ogni brano;
  - **Invia il MIDI Clock**, con Song Position Pointer, Start, Continue e Stop: l'arpeggio dello strumento segue il tempo del brano (UTILITY › MIDI › MIDI Sync = MIDI);
  - **Scaletta**: durata di ogni brano e totale, avanzamento della serata con barra, **ordine casuale** tra i brani non ancora suonati;
  - **Trascina e rilascia**: file MIDI sulla pagina per aprirli, sulla scaletta per aggiungerli; una scaletta `.s90chain` si apre;
  - **Righello** al posto della barra di avanzamento: misure, cambi di metro, tratto del loop. Si tocca per spostarsi; le maniglie A e B sono grandi (anche per il tablet), si trascinano e scattano alla misura più vicina; in più «A qui» e «B qui»;
  - **Mostra sulla tastiera** le note di un canale, con la tastiera sotto i canali (MPL-12).

## 0.37
- Nuova scheda **MIDI Player** (fase 1 della specifica 10):
  - riproduzione di file MIDI tipo 0 e 1 sull'S90 ES con Play, Pausa, Stop, misura avanti e indietro, posizione in misure e minuti, Panic;
  - loop tra due misure, tempo dal 25 al 200 %, trasposizione;
  - Mute e Solo per canale; le note non restano mai appese;
  - **Suoni del brano**: lascia lo strumento com'è, GM (modo Multi e GM System On) oppure un Multi USER. Si impostano all'apertura del brano o con «Imposta lo strumento», mai a ogni Play;
  - **Scaletta**: brani in ordine, ognuno con i suoi suoni, passaggio automatico al successivo, salvataggio in un file `.s90chain`. È la Chain del modo Sequence Play dello strumento, portata nell'app;
  - **Salva per lo strumento**: il brano in Format 0, l'unico che il Sequence Play legge da una memoria USB;
  - i SysEx del file per l'S90 ES partono solo se lo scegli; quelli per altri strumenti mai.
- Il loop non fa più ricaricare la voce a ogni giro: lo stato dei canali (banco, programma, controller) riparte solo se è cambiato. Stop e pausa rilasciano anche i pedali Sustain e Sostenuto.
- Durante la riproduzione l'app sospende le letture periodiche dello strumento; il traffico del player compare nel monitor MIDI.

## 0.36
- Pannello: le linee di ASSIGN e MEF sono come sullo strumento (linea dalla scritta a un'asta tra i due tasti, con una freccia verso ciascun tasto). La linea verticale dei comandi di riproduzione parte dalla prima striscia, tocca la seconda e finisce su REMOTE. I simboli ■ ▶ ● e ⏮ ◀◀ ▶▶ sono disegnati: su Windows non compaiono più come emoji.
- Nome unico **S90ES Architect** ovunque: progetto, eseguibile, documenti. Il Catalogo suoni scrive la nuova intestazione dell'indice e legge ancora quelli già creati. Tolte le migrazioni dal nome precedente (impostazioni e cartella del catalogo della 0.22).

## 0.35
- Allineamento più affidabile quando l'interfaccia è occupata: una risposta dello strumento arrivata in tempo ma letta in ritardo non viene più scartata (in MASTER l'app passava a chiedere voce, kit, performance e multi senza motivo).
- Monitor MIDI: i Note On con velocity 0 non producono più avvisi nel log.
- Il log segnala per nome i passaggi dell'interfaccia che bloccano il ciclo MIDI per più di 150 ms.
- Le finestre «Collegamento MIDI» e «Impostazioni» non sono mai più alte dello schermo: il contenuto scorre e i pulsanti restano visibili.
- ASSIGN e MEF come sullo strumento: la linea con le frecce unisce i due tasti, e si sceglie cliccando la scritta o la linea (sullo strumento si premono i due tasti insieme). Ogni tasto sceglie solo il suo gruppo.
- Doppio clic (o doppio tocco) su un cursore: torna a metà.

## 0.34
- Pannello allineato allo strumento in modo sistematico (tabella in specifica 09).
- ARPEGGIO accende e spegne l'arpeggio della voce, del kit, della performance o del multi scelti, e il LED segue anche il tasto premuto sullo strumento.
- Control slider: ARP FX, EQ, VOLUME e Tempo mandano gli stessi messaggi dello strumento in ogni modo; i cursori dell'app mostrano i valori della patch e si muovono quando muovi quelli dello strumento. Dove lo strumento non ha un messaggio (MEF, EQ in VOICE) l'app lo dice.
- EFFECT BYPASS non ha un messaggio MIDI: il tasto è solo informativo.
- Dopo un cambio di modo o di programma dall'app, l'app rilegge lo strumento.
- s90es-probe 2.4: prova B5 per il Parameter Request dell'arpeggio.

## 0.33
- In MASTER l'app si accorge anche dei cambi di master fatti sullo strumento, che non trasmette niente: finché lo strumento è in MASTER ricontrolla il master ogni secondo e mezzo.

## 0.32
- MASTER come sullo strumento: si accende anche il LED di VOICE o PERFORM secondo ciò che il master richiama, e il display mostra «Voice:PRE1:001(A01)» o «Performance:USER:001(A01)» con il numero del master.
- PERFORM: il nome mostra la categoria, come sullo strumento («Co:PianoMarvl»).
- Quando cambi master, voce o performance sullo strumento, l'app ricontrolla che cosa è scelto e si allinea, anche passando a MASTER.

## 0.31
- Copia dello strumento: l'app ricorda la memoria dell'S90 ES (voci USER, drum kit, performance, multi, master) e la ricarica all'avvio, così il pannello mostra subito i nomi veri anche cambiando modo sullo strumento. Si aggiorna da sola a ogni lettura o scrittura e quando scegli una memoria sullo strumento; per rileggerla tutta, ⋯ › «Aggiorna la copia» nel Librarian (circa 3 minuti).
- Data dial: in PERFORM, MULTI e MASTER il clic apre la schermata con tutte le memorie del modo, come per le voci.
- I testi dell'app non citano più altri programmi: i file .all sono «Total Library S90 ES», i nuovi suoni partono da «valori iniziali».

## 0.30
- Pannello: il tasto MUTE funziona in PERFORM e MULTI. Con MUTE acceso, i tasti numerici zittiscono e riattivano le parti (acceso = la parte suona); prima il tasto era solo disegnato e non mandava niente.
- Il Mute del mixer avvisa quando lo strumento non può sentirlo (non collegato o Live spento).

## 0.29
- All'avvio l'app si allinea allo strumento: riconosce il modo (VOICE, PERFORM, MULTI, MASTER) e il programma scelti, li mostra sul pannello e carica la patch nell'editor del suo tipo. Lo stesso con «Allinea allo strumento» nel pannello Collegamento MIDI.

## 0.28
- Terza sessione di prove: la scelta di multi e master e l'invio all'edit buffer funzionano sullo strumento.
- EQ di Element e tasti: l'editor mostra solo i valori che il tipo scelto usa (con P.EQ risonanza, frequenza e guadagno; con Boost e thru nessuno), come li tiene lo strumento.
- Catalogo suoni: una voce passata dallo strumento e l'originale sono riconosciuti come lo stesso suono anche se differiscono nei valori di EQ che lo strumento azzera. All'apertura il catalogo aggiorna da solo le impronte.

## 0.27
- Seconda sessione di prove con lo strumento.
- «Invia» all'edit buffer (anche ascolto dal catalogo e dalla libreria) manda il Bulk Header e Footer come lo strumento: senza, lo strumento ignorava i dati.
- Scelta del programma dal pannello e dalla libreria: in MULTI con Bank Select 63/65, in MASTER con Master Number Select; prima il Program Change non cambiava multi e master.
- Il pannello segue anche il passaggio a MULTI fatto sullo strumento.
- Se il drum kit non arriva, il messaggio dice di sceglierne uno sullo strumento (lo strumento lo invia solo quando è scelto).

## 0.26
- Correzioni dalla prima sessione di prove con lo strumento vero (612 patch lette dalla memoria, nessun valore fuori posto dopo le correzioni).
- Detune delle parti di performance e multi: ora si legge e si scrive come fa lo strumento (prima un Detune a 0 Hz appariva sbagliato e un valore modificato arrivava errato).
- Gli interruttori raccolti in un solo byte (ricezione dei controller delle parti; canale, MIDI e TG delle zone; trasmissione delle zone; Controller Set e LFO comune degli Element) sono ora interruttori separati: prima l'editor ne mostrava uno solo e cambiandolo cancellava gli altri.
- EQ di Element e tasti: i guadagni che il tipo scelto non usa non compaiono più e non fanno scattare l'avviso «dati non plausibili».
- Master: la funzione dei cursori comprende Volume.
- Se lo strumento non manda l'edit buffer, il messaggio spiega che lo manda solo per il modo in cui si trova.
- Il pannello segue il passaggio a PERFORM fatto sullo strumento; ASSIGN 1 e 2 mandano CC 18 e 19 come lo strumento.
- Performance, multi e master nuovi partono con la ricezione e la trasmissione dei controller accese.

## 0.25
- Pannello dello strumento più realistico, ricavato dalle foto: vernice nera opaca con grana, fiancate in legno bordeaux, tasti in gomma con ombra, LED con cupola e alone, cursori rigati con la riga bianca (rossa sul MASTER VOLUME) e le scale stampate, display incassato, manopola con la sfera lucida, panno rosso dietro i tasti e tasti neri lucidi.

## 0.24
- Editor: ogni parametro ha la sua descrizione nella striscia in basso, in italiano e in inglese (prima mancava per 360 parametri: arpeggio, controller, sistema, parti, zone, tasti della batteria, voci plug-in).

## 0.23
- L'app si chiama **S90ES Architect**. Al primo avvio le impostazioni e il catalogo suoni nella cartella predefinita passano da soli al nuovo nome (`Documenti/S90ES Architect/Catalogo suoni`).

## 0.22
- Nuovo logo S90ES Architect: due semicerchi attraversati da un'onda, «S90ES» a pennello e «ARCHITECT» in Montserrat, con il nero e l'alone lime della brochure dello strumento.
- Schermata iniziale con il logo animato; un clic o un tasto la chiude, e si può spegnere nelle Impostazioni.
- Icona dell'app per Windows, macOS e Linux.

## 0.21
- Catalogo: si scelgono più suoni insieme (Ctrl+clic, Maiusc+clic, Ctrl+A).
- Catalogo: «Aggiungi a una libreria…» mette i suoni scelti in una libreria aperta o in una nuova, nelle prime posizioni libere o da una posizione in avanti, con un'anteprima di cosa succede; l'origine di ogni suono può andare nel commento.
- Catalogo: raccolte, cioè selezioni personali di suoni da librerie diverse, senza limiti e nell'ordine che vuoi; si riempiono con un menu o trascinando i suoni.
- Librarian: «Controlla la libreria…» segnala voci usate che mancano e schede PLG necessarie; gli stessi avvisi compaiono prima di trasmettere.

## 0.20
- Librarian: più librerie aperte insieme, ognuna nella sua linguetta; chiudendone una modificata l'app chiede di salvare.
- Librarian: trascinamento delle posizioni scelte, per riordinarle o per copiarle in un'altra libreria rilasciandole sulla sua linguetta.
- Librarian: la ricerca (Ctrl+F) guarda in tutte le librerie aperte.
- Monitor MIDI (clic su «MIDI ▸»): messaggi inviati e ricevuti con i SysEx Yamaha spiegati, filtri, pausa, copia e salvataggio.
- Tastiera o controller esterno: porte ausiliarie con MIDI Thru; la tastiera esterna può suonare l'S90 ES sul suo canale.
- Alla riconnessione l'editor controlla l'edit buffer e, se è cambiato, chiede quale versione tenere.
- Impostazioni: copia o salva il log di oggi per segnalare un problema.

## 0.19.2
- Collegamento: la ricerca automatica non si ferma più sul simulatore interno; quando l'app è collegata al simulatore l'indicatore dice «Simulatore».
- Il simulatore parte con valori sensati e segue Mode Change, Bank Select e Program Change.
- Editor Voice e Drum Kit: «Scegli una voce…» e «Scegli un kit…» mettono lo strumento in modo VOICE sul programma scelto e lo leggono nell'editor.
- Editor: se l'edit buffer letto ha molti valori fuori intervallo, l'app lo segnala.
- Key range: maniglie separate anche con un solo tasto; oltre il bordo si arriva a C-2 e G8; doppio clic per tutta l'estensione; intervalli invertiti (Low più alto di High) mostrati in due tratti.
- Curve dell'EQ: il punto resta nel grafico anche per frequenze sotto i 20 Hz.
- Catalogo: un solo comando «Espandi versioni» / «Comprimi versioni».
- s90es-probe 2: sessione guidata di prove con piano, ripresa, riepilogo, risultati.json e zip da mandare.

## 0.19.1
- Tastiera degli intervalli: l'estremità destra delle fasce ora si trascina (era coperta dalla barra di scorrimento).
- Mixer: tutte le parti su una riga alta quanto la pagina; se non entrano, la riga scorre (barra, rotella o trascinamento).
- Mixer: M, S e fader centrati; il fader ha la scala 0–127 e un campo con il valore, che si può scrivere.
- Multi nuovo: parte n sul canale n.

## 0.19
- Librarian: ordinamento della vista per colonna; «Ordina la selezione» per nome, categoria o commento; ricerca su tutti i banchi (Ctrl+F); Seleziona tutto e Inverti.
- Librarian: «Scambia…» anche tra banchi diversi; ricerca e rimozione dei duplicati con le parti che seguono la copia tenuta.
- Librarian: la copia porta con sé le voci usate da performance e multi (chiede, sempre o mai); trasmissione e ricezione della selezione con le voci usate.
- Librarian: «Seleziona sullo strumento» (Program Change); esportazione dei nomi in testo e della Instrument Definition di Cakewalk/SONAR; all'avvio libreria vuota o l'ultima aperta.
- Editor: copia, incolla e scambio di Element, tasti, parti e zone; copia e incolla di un gruppo (inviluppi anche tra tipi diversi, effetti, EQ) su una o più istanze.
- Editor: più Element, tasti o parti modificati insieme (Ctrl+clic, Maiusc+clic).
- Editor: tastiera con gli intervalli di Element, parti e zone, con le estremità da trascinare.
- Editor: curve teoriche di filtro, EQ e Master EQ con i punti da trascinare.
- Drum Kit: LISTA TASTI con wave, livello, pan, accordatura, gruppo alternato, mandate e uscita.
- Performance e Multi: Voice Copier, copia di una performance nel multi (PF Copy), Reset e GM Reset, interruttore della parte (Layer Switch), Mute e Solo nel mixer; Master Effect nello schema degli effetti.
- Master: in modo PERFORM o MULTI il programma richiamato è una memoria utente con il nome dalla libreria.

## 0.18
- Pannello: CATEGORY SEARCH apre tutte le voci della categoria in tutti i banchi.
- Pannello: in PERFORM, MASTER e MULTI il display mostra la memoria del modo (nome dalla libreria, se letta); ogni modo ricorda il suo programma; in MASTER resta acceso anche il modo richiamato dalla memoria, se la libreria lo sa.
- Pannello: segue il cambio di modo fatto sullo strumento, se lo strumento lo trasmette; tutti i SysEx non richiesti finiscono nel log.
- Performance e Multi: MIXER con le parti (voce, canale, volume, pan, mandate); la parte in modifica è sempre in evidenza; avviso sui limiti del Multi Voice Edit.

## 0.17
- Editor: striscia informativa con descrizione, intervallo e predefinito del parametro scelto (indirizzo SysEx solo in debug).
- Editor: valore esatto con doppio clic, menu ⋯ con valore predefinito, iniziale e centro, tastiera (frecce, Maiusc).
- Impostazioni: comandi grandi per il tocco; indirizzi SysEx per il debug.
- Elenco dei parametri da verificare e senza descrizione (docs/Catalogo/parametri_da_verificare.md).

## 0.16
- Editor: A/B con due fotografie (A e B), stato «modificato», conferme prima di sostituire.
- Editor: «Chiudi» e «Salva nella libreria…»; Voce nuova e Chiudi chiedono prima di perdere modifiche.
- Scelta della posizione nella libreria, con posizioni libere e occupate (dal Catalogo e dagli editor).
- Comandi dell'editor che vanno a capo nelle finestre strette.

## 0.15.2
- Librarian: conferma prima di Nuova, Apri e chiusura con modifiche non salvate; campo di rinomina dentro il riquadro.
- Salvataggio sicuro di librerie `.all` e indice del catalogo (file temporaneo, copia `.bak`, ripristino automatico).
- Catalogo suoni: sigla e nome esteso delle categorie, filtro per sottocategoria (anche «non compilata»), finestra «Dove si trova» con copie identiche e altre versioni.
- Griglia del dial e display: nomi reali delle posizioni USER dopo una lettura dallo strumento.
- Editor: categorie con sigla e nome esteso.
- Un solo comando per il collegamento MIDI (l'indicatore di stato in alto).
- Finestra Informazioni completa.

## 0.15
- Catalogo: suoni con lo stesso nome raggruppati come versioni, con le differenze; impronte che ignorano i byte che non cambiano il suono.

## 0.14
- Catalogo: filtri per categoria, origine, valutazione, preferiti e commenti; ordinamento per colonna; cartella configurabile (solo io / tutti gli utenti).
- Editor: cursori trascinabili, catena degli effetti leggibile, pagina OTHER senza byte riservati.

## 0.13
- Editor: controlli visivi per tipo di parametro, schermata di scelta per le liste lunghe, schema della catena degli effetti.

## 0.10 – 0.12
- Editor Drum Kit, Performance, Master e Multi; inviluppi grafici; fotografia A/B e Reset; parametri degli effetti secondo il tipo.

## 0.5 – 0.9
- Voice Editor, pannello completo dello strumento collegato agli editor, lente d'ingrandimento, MIDI Player con consenso per i SysEx.
