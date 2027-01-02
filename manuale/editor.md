# Editor

La scheda **Editor** ha un editor per ogni tipo di programma: **Voice**, **Drum Kit**, **Performance**, **Master** e **Multi**. Funzionano tutti allo stesso modo; le differenze sono in fondo alla pagina.

![Il Voice Editor](img/editor-voice.png){ .schermata }

## Aprire un suono

```mermaid
flowchart LR
    subgraph U[Tu]
        A([Inizio]) --> B{Da dove?}
        B -- strumento --> C[Leggi dallo strumento]
        B -- "programma dello strumento" --> D["Scegli una voce… / Scegli un kit…"]
        B -- libreria --> E["Librarian › Apri nell'editor<br/>o Dalla libreria"]
        B -- catalogo --> F["Catalogo › Modifica"]
        B -- da zero --> G[Voce nuova]
    end
    subgraph AP[App]
        H[Carica il suono nell'editor]
        I["Ricorda da dove viene<br/>(strumento, posizione della libreria, catalogo)"]
    end
    subgraph S["S90 ES"]
        J[Edit buffer]
    end
    C --> J -. Bulk Dump .-> H
    D --> J
    E --> H
    F --> H
    G --> H
    H --> I --> Z([Pronto da modificare])
```

| Comando | Che cosa fa |
| --- | --- |
| **Leggi** | Legge il suono nell'edit buffer dello strumento, cioè quello scelto in quel momento. Se lo strumento è in un altro modo (per esempio in PERFORM mentre sei nel Voice Editor) l'app lo dice e propone di cambiare modo e leggere; per un drum kit propone di sceglierne uno. |
| **Scegli…** (voce o kit) | Mette lo strumento in modo VOICE sul programma scelto e lo legge nell'editor. |
| **Scegli…** (performance, multi, master) | Mostra le 128 posizioni utente con i nomi (dalla copia dello strumento o dalla libreria aperta). Con lo strumento collegato lo mette nel modo giusto sulla posizione scelta e la legge nell'editor; offline la apre dalla libreria aperta nel Librarian. Non serve passare dal pannello. |
| **Libreria ▾** › **Dalla libreria** | Apre il suono selezionato nel Librarian. |
| **Voce nuova ▾** (Kit nuovo, Performance nuova…) | Il menu *Nuovo suono*: **Da zero (Init)**, **Da una voce dello strumento…**, **Dalla posizione scelta nel Librarian**, **Dal Catalogo suoni…**, **Da un file (SysEx)…** (un `.syx` o un file di un solo suono di ES Tools: `.voi`, `.drm`, `.prf`, `.mix`, `.mst`; si apre il primo suono del tipo dell'editor). Un **Annulla** riporta il suono che c'era prima, con le sue modifiche. |

Anche il [Catalogo Suoni](catalogo.md) apre una copia di un suono con **Modifica**.

Sotto il nome l'editor dice **da dove viene** il suono (per esempio *Libreria USER1:001 (A01)*) e **dove sono i valori**:

| Stato | Significato |
| --- | --- |
| *Valori confermati dallo strumento* | Quello che vedi è quello che c'è nell'edit buffer. |
| *Modifiche inviate dal vivo allo strumento* | Stai modificando con **Dal vivo** acceso. |
| *Valori dell'applicazione: non ancora nello strumento* | Lo strumento ha un'altra versione: **Invia** per sentirla. |
| *Offline: valori dell'applicazione* | Lo strumento non è collegato. |

## Muoversi tra i parametri

In alto ci sono le **schede** dei cinque editor: quella scelta è unita al riquadro sotto, le altre restano più tenui.

A sinistra ci sono le **aree**: i parametri raggruppati per quello che vuoi fare, invece che per pagina dello strumento. Per una voce: **Quick Edit**, **Oscillatori / Layer e split**, **Filtro ed EQ**, **Inviluppi**, **Velocity**, **Key tracking**, **Modulazione (LFO)**, **Controller**, **Effetti** e **Arpeggiatore**. Performance e multi hanno **Parti** al posto degli oscillatori e il **Mixer**; il master **Programma**, **Zone** e **Controller delle zone**; il drum kit **Kit**, **Tasto** e l'**Elenco dei tasti**. Sotto il nome dell'area scelta c'è una riga che dice che cosa contiene. Ogni parametro sta in almeno un'area.

Ogni riquadro dice **da quale pagina viene** (per esempio *Element 1 · Filtro* o *Comune · Effetti*): è la pagina dello strumento e del manuale Yamaha in cui ritrovarlo. Una pagina dello strumento chiesta da altrove (dal pannello, dalla ricerca) si apre nell'area che la contiene.

Sotto i comandi, **Un Element** / **Tutti gli Element** (per le parti **Una parte** / **Tutte le parti**, per le zone e i tasti lo stesso) cambia la vista:

- **Un Element**: i riquadri con cursori e grafici dell'Element scelto a sinistra (tasti **1–4**).
- **Tutti gli Element**: una **tabella** con una riga per Element (o parte, zona, tasto in uso) e una colonna per parametro, raggruppate per sezione. Il nome dell'onda o della voce resta fermo a sinistra mentre la tabella scorre. Ogni cella ha il valore e il suo cursore: con il mouse un clic porta il valore in quel punto e si trascina; il **tasto destro** apre un riquadro con **−** / **+**, il cursore e il campo per scriverlo. Con il dito o la penna si trascina la maniglia, e un tocco apre il riquadro. Le liste mostrano il disegno e il nome. Gli **inviluppi** e le **scalature** sono miniature in proporzione: un clic le apre sotto la riga, con il grafico grande e i valori di ogni fase. L'editor ricorda la vista scelta per ogni tipo.

![L'area Velocity con Tutti gli Element](img/editor-voice-amp.png){ .schermata }

| Per | Fai così |
| --- | --- |
| Cambiare un valore | Trascina il cursore, oppure le frecce della tastiera (++shift++ per passi più grandi); ++page-up++ e ++page-down++ spostano di un quarto dell'escursione, ++home++ e ++end++ portano al minimo e al massimo. Con il mouse fermo un attimo sul cursore, la **rotella** lo sposta di un passo per tacca (++shift++ o ++ctrl++: dieci passi); finché il puntatore si muove, la rotella scorre la pagina. |
| Scrivere un valore preciso | **Doppio clic** sul valore, scrivi, ++enter++. |
| Tornare al predefinito, al valore iniziale o al centro | Il pulsante **⋯** accanto al parametro. |
| Sapere che cosa fa un parametro | Selezionalo: la **striscia in basso** mostra descrizione, intervallo e valore predefinito. |
| Accendere o spegnere un Element (o una parte della performance) | La **spia** sul suo pulsante, un **clic destro** sul pulsante o una **pressione lunga** (tocco, penna). Il numero barrato vuol dire spento. |
| Modificare più Element (tasti, parti, zone) insieme | ++ctrl++ + clic o ++shift++ + clic sui numeri: i valori numerici cambiano della stessa quantità, liste e interruttori prendono lo stesso valore. |

Inviluppi, filtri ed EQ hanno un **grafico** con i punti da trascinare. Per gli intervalli di tasti e velocity (Element, parti, zone) c'è una **tastiera con le fasce**, con le estremità da trascinare; doppio clic per tutta l'estensione.

**Cercare un parametro**: il campo **Cerca un parametro…** sopra le aree trova un parametro per nome (anche quello dello strumento), pagina o gruppo; un clic, o ++enter++, apre l'area che lo contiene e lo sceglie. Ogni risultato, e la striscia in basso, dice **dove si trova sullo strumento**, per esempio `VOICE ▸ EDIT ▸ ELEMENT 2 ▸ [F3] FILTER ▸ FEG`.

**Note e velocity dalla tastiera**: accanto ai campi di nota e di velocity (estensioni, intervalli di velocity, punti di scalatura) c'è **🎹**: premilo e suona un tasto sullo strumento o sulla tastiera esterna, e la nota (o la sua velocity) diventa il valore. Per un intervallo servono due tasti, uno per estremo. Premendo di nuovo 🎹, o con ++esc++, si annulla.

**Tempo dell'arpeggio**: accanto a **Tempo** c'è **Tap**: batti i quarti (almeno due tocchi; si ricomincia dopo due secondi di pausa). Con il parametro scelto va bene anche la barra spaziatrice.

**SysEx di un parametro**: il pulsante **⋯** ha **Copia il SysEx (Parameter Change)**, il messaggio che l'editor invia per quel valore; ++ctrl+shift+c++ copia quello del parametro scelto. Con *Mostra l'indirizzo SysEx dei parametri* acceso, il messaggio è anche nella striscia in basso.

Un **«?»** accanto a un parametro vuol dire che lo descrive una sola fonte o le fonti non concordano: il valore è giusto, la descrizione è da verificare sullo strumento.

### Scegliere da un elenco

Onde, tipi d'arpeggio, effetti, filtri, forme dell'LFO, accordature e le altre liste si aprono in una **griglia** con, sotto ogni nome, una riga che lo spiega: per un arpeggio il tempo, le misure e il tipo di suono per cui è pensato (dal Data List); per un effetto il nome completo; per un'onda quello che si ricava dalla sigla (stereo, mono, livello di tocco, variante), segnato *da verificare*. Filtri, LFO, curve di velocity ed EQ hanno anche una piccola **figura**. In cima c'è a che cosa serve il parametro, in basso la spiegazione dell'elemento sotto il puntatore; la ricerca trova anche le parole delle descrizioni.

Nelle destinazioni dei controller (ASSIGN, Control Set) i parametri d'effetto mostrano il **nome vero** per il tipo d'effetto scelto ora («Reverb P1 · Reverb Time») o *non usato*.

Le **onde** si scelgono come i suoni nella griglia del pannello: un clic sceglie e la schermata **resta aperta**, così se ne provano altre suonando; il doppio clic sceglie e chiude; ++esc++, **Chiudi** o un clic fuori chiudono tenendo l'ultima scelta.

Per le altre liste, con lo strumento collegato e **Dal vivo** acceso, **▶** fa sentire una scelta senza chiudere: una nota, il tasto della batteria o, per l'arpeggio, un accordo con l'arpeggio acceso. Chiudendo senza scegliere si torna al valore di prima.

Nelle parti di performance e multi, **Attack**, **Decay**, **Sustain** e **Release** di Amp e Filter sono **scostamenti** dall'inviluppo della voce. Il grafico lo mostra così: la forma **tratteggiata** è *nessuno scostamento*, quella piena dice che cosa si allunga, si accorcia, si alza o si abbassa. Non è l'inviluppo della voce, che dipende dai suoi Element.

L'area **Effetti** ha in alto lo **schema** della catena: Insertion A e B (in serie o in parallelo), Chorus e Reverb con i loro ritorni, e per performance e multi il Master Effect. Un clic su un blocco apre sotto **solo quell'effetto**, con tutti i parametri del suo tipo; il blocco scelto è pieno. **Un effetto** / **Tutti gli effetti**, in alto a destra, passa alla vista con tutti gli effetti affiancati, per confrontarli. Un blocco è *spento* quando il tipo è Thru o No Effect; un'insertion è *non usata* quando nessun Element ci passa (InsFX Send su thru o sull'altra insertion per tutti). Le **connessioni** si cambiano anche sullo schema: la pastiglia sotto le insertion passa da parallelo ad A → B a B → A, quella sulla freccia tra Chorus e Reverb apre il cursore della mandata. Sotto lo schema c'è sempre il riquadro **Routing**, con le stesse connessioni e, per tutti e quattro gli Element insieme, dove entra ciascuno (thru, InsA, InsB) e quanto manda a Reverb e Chorus. Gruppo, Rcv Note Off, Key Assign, Alternate Group e pan dell'Element sono in **Oscillatori / Layer e split**. In performance e multi il riquadro **Routing** dice quali parti usano le insertion della loro voce: un pulsante per parte (più ingresso audio e parti PLG), **al massimo otto accese insieme**, come sullo strumento (INS SW).

L'area **Modulazione (LFO)** ha un **disegno** in testa a ogni riquadro: per l'LFO dell'Element l'andamento dal tasto premuto (ritardo, entrata graduale, forma, velocità); per l'LFO comune la forma, l'inviluppo (ritardo, entrata, tenuta, uscita) e i passi dell'**onda utente**, da trascinare. Il disegno è indicativo: le proporzioni seguono i valori, non i secondi. Se l'LFO non muove niente (vibrato, wah e tremolo a zero, o nessuna quantità nelle destinazioni) il disegno lo dice. I nomi dei parametri sono in chiaro («Vibrato», «Riparte a ogni tasto»); il nome dello strumento è nel suggerimento.

## Ascoltare e confrontare

| Comando | Che cosa fa |
| --- | --- |
| **Dal vivo** | Ogni modifica va subito allo strumento (Parameter Change). Spento, le modifiche restano nell'app finché non premi **Invia**. |
| **Invia** | Manda tutto il suono all'edit buffer. Non si memorizza nulla. |
| **Porta lo strumento in …** | Quando lo strumento è in un altro modo da quello del suono aperto (per esempio in VOICE mentre modifichi una performance), sotto i comandi compare un avviso con questo pulsante: cambia modo e rimanda il suono dell'editor, così le modifiche si sentono (cambiando modo lo strumento ricarica dalla memoria). |
| **A** / **B**, **Fotografa** | Due fotografie del suono. **Fotografa A** salva i valori attuali in A; poi modifichi, **Fotografa B**; passando tra A e B senti la differenza. L'app chiede conferma prima di sostituire valori che non sono in nessuna delle due. |
| **Reset** | Torna ai valori di partenza, come all'apertura o all'ultimo Store. **Annulla** riporta le modifiche. |
| **Annulla** / **Ripeti** | Ogni modifica si può annullare. |

## Copiare e incollare

| Che cosa | Come |
| --- | --- |
| Un Element, un tasto, una parte, una zona | **Copia**, scegli la destinazione, **Incolla**. **Scambia…** li inverte. |
| Un gruppo di parametri (un inviluppo, un effetto, l'EQ) | Menu **⋯** del gruppo › **Copia**, poi **Incolla qui** o **Incolla in tutti gli Element** (tasti, parti, zone). Gli inviluppi si incollano anche tra tipi diversi. |

## Conservare il lavoro

```mermaid
flowchart LR
    subgraph U[Tu]
        A([Suono modificato]) --> B{Dove lo vuoi?}
        B -- "nello strumento" --> C["Store…: scegli la posizione USER"]
        B -- "nella libreria" --> D["Rimetti nella libreria<br/>o Salva nella libreria…"]
        C --> E{Confermi?}
        E -- no --> Z([Fine])
    end
    subgraph AP[App]
        F[Scrive, rilegge, confronta]
        G[Aggiorna la libreria aperta]
        H[Aggiorna la copia dello strumento]
    end
    subgraph S["S90 ES"]
        M[(Memoria USER)]
    end
    E -- sì --> F --> M
    F --> H
    D --> G
    G --> Z
    H --> Z
```

| Comando | Dove va il suono |
| --- | --- |
| **Store…** | In una posizione USER dello strumento. Propone la posizione da cui il suono è stato letto (dallo strumento o dalla libreria) o quella dell'ultimo Store, con la nota *da dove viene*. La finestra mostra che cosa c'è già in quella posizione: quello che c'era si perde. Dopo la scrittura l'app rilegge e controlla. |
| **Libreria ▾** › **Rimetti nella libreria** | Nella stessa posizione della libreria da cui l'hai aperto. |
| **Libreria ▾** › **Salva nella libreria…** | In una posizione a scelta della libreria aperta nel Librarian, con le posizioni libere e occupate. Funziona anche offline. |
| **Libreria ▾** › **Salva su file (SysEx)…** | In un file `.syx`: il dump dell'edit buffer come lo manda lo strumento. Si riapre con **Da un file (SysEx)…** o dal Librarian, e si può mandare allo strumento con qualunque programma per SysEx. |
| **Chiudi** | Chiude il suono; se ci sono modifiche, l'app chiede se salvarle prima. |

!!! warning "Store"
    Lo Store sostituisce la posizione dello strumento e non si recupera dallo strumento. Al primo Store, se non c'è ancora una copia di sicurezza, l'app propone di farla (vedi [La copia di sicurezza](librarian.md#la-copia-di-sicurezza)). Con la comunicazione instabile lo Store è spento, salvo conferma esplicita.

## Se il collegamento si interrompe

Se il collegamento cade mentre modifichi e nel frattempo l'edit buffer dello strumento cambia, al ritorno l'app chiede: **Ripristina sullo strumento** (rimanda la versione dell'app) o **Tieni quella dello strumento**. L'app non scrive mai da sola nella memoria dello strumento.

## I singoli editor

### Voice

Common e quattro Element. Per ogni Element: onda (con la scelta per categoria e la ricerca), intonazione, filtro, ampiezza, LFO, EQ. L'EQ mostra solo i valori che il tipo scelto usa: con P.EQ risonanza, frequenza e guadagno; con Boost e thru nessuno. Nel filtro, i parametri che il tipo scelto non usa restano visibili ma spenti, con il motivo nel suggerimento: il passa alto (HPF) solo con LPF12 e LPF6, **Distanza** solo con i filtri doppi e LPF12+BPF6, niente risonanza con LPF6, niente con thru. Con **BPFw** la risonanza diventa **Larghezza** della banda, e il grafico la mostra così.

### Drum Kit

![Il Drum Kit Editor](img/editor-drum.png){ .schermata }

Un livello Common e un livello per ogni tasto del kit. Il tasto in modifica si sceglie con le frecce **Tasto precedente** e **Tasto successivo**, oppure con **Segui le note suonate**: il tasto che suoni sullo strumento o sul pannello diventa quello in modifica.

**LISTA TASTI** mostra tutti i tasti in una tabella: onda, livello, pan, accordatura, gruppo alternato, mandate e uscita.

![La lista dei tasti](img/editor-drum-tasti.png){ .schermata }

!!! note "Drum kit e strumento"
    Lo strumento manda l'edit buffer di un drum kit solo quando un kit è scelto. Se la lettura non arriva, scegli un kit sullo strumento (tasto [DRUM KITS]) o usa **Scegli un kit…**.

### Performance

Quattro parti, ognuna con la sua voce, più gli effetti e l'arpeggio comuni.

![Il Performance Editor](img/editor-performance.png){ .schermata }

- **MIXER**: tutte le parti in fila con voce, canale, volume, pan e mandate (pan e mandate con le manopole: si trascinano in verticale, doppio clic per scrivere il valore); **Mute** e **Solo** (con **S** su una o più parti suonano solo quelle, senza zittire le altre una per una; **M** zittisce una parte anche se è in solo; **Tutte udibili** toglie tutti gli M e gli S. È solo un ascolto: sullo strumento la parte va a volume 0, ma il volume vero resta nella performance, anche se la rileggi dallo strumento). Il LED accanto al nome della parte si accende quando la parte riceve note sul suo canale: dal MIDI Player, dalla tastiera dell'app, da un controller esterno o suonando lo strumento.
- **Cambiare la voce di una parte**: **Voce…** sotto il nome della parte nel MIXER, oppure **Scegli…** nell'area **Parti**. Si apre la griglia dei suoni, con categorie, ricerca e preferiti; con **Dal vivo** la parte cambia subito anche sullo strumento.
- **Copia da un multi…**: quattro parti consecutive di un multi della libreria aperta diventano le parti 1–4 della performance (voce, volume, pan, mandate, EQ e le altre impostazioni della parte) e vengono accese; effetti e impostazioni comuni restano. È il verso inverso di **Copia una performance** del multi.
- **Voice Copier**: copia in una parte una voce utente o un drum kit della libreria aperta. Le opzioni portano con la voce il nome e la categoria, gli effetti (Reverb e Chorus, con le mandate) e l'arpeggio, così la parte suona come la voce in modo VOICE.
- **Modifica** accanto alla voce della parte la apre nel Voice Editor (o nel Drum Kit Editor). Con lo strumento collegato la si sceglie e si legge dallo strumento; offline la si prende dalla libreria aperta, se è una voce utente. Una barra in alto ricorda da dove vieni: **Torna a Performance** rimette lo strumento nel modo della performance e le rimanda il suo edit buffer. Per tenere le modifiche alla voce, memorizzala (Store) prima di tornare.
- L'interruttore della parte (Layer Switch) la toglie dal suono senza perderne le impostazioni.
- **Voci utente**: se le parti usano voci USER, una riga sotto i comandi le elenca e dice se nella libreria aperta mancano o sono diverse da quelle dello strumento. La performance non contiene le voci: altrove suonerebbe diversa. **Copia le voci nella libreria** le prende dalla copia dello strumento; salvando la performance nella libreria l'app chiede se copiarle insieme. Vale anche per il multi.

### Multi

Sedici parti su sedici canali, per suonare brani da un sequencer o dal [MIDI Player](player.md).

![Il Multi Editor, vista MIXER](img/editor-multi.png){ .schermata }

- **MIXER** come nella performance: le strisce si stringono per far entrare tutte le 16 parti, e le parti PLG stanno in un gruppo a parte che si apre a richiesta. Il numero della parte mostra il canale solo se è diverso; la categoria della voce sta sopra il nome. **Voce…** sotto il nome di ogni parte cambia la sua voce; il LED dice quali parti stanno ricevendo note (per esempio da un brano del MIDI Player).
- **Voice Copier**, **Copia una performance** (PF Copy), **Reset** e **GM Reset**.
- **Modifica** accanto alla voce di una parte la apre nel suo editor, come nella performance; **Torna a Multi** riporta qui.
- Un multi nuovo parte con la parte *n* sul canale *n*.

!!! note "Voci delle parti"
    Sullo strumento, nel modo Multi si possono modificare solo le Normal Voice delle parti (non i Drum Kit né le voci Plug-in), e si memorizzano come User Voice.

### Master

Un master richiama una voce, una performance o un multi e può dividere la tastiera in **4 zone**.

![Il Master Editor](img/editor-master.png){ .schermata }

- **Mode**: Voice, Performance o Multi, con il programma richiamato. **Modifica** apre il programma richiamato nel suo editor; **Torna a Master** riporta qui.
- **Zone 1–4**: con **Enable Zones** acceso, ogni zona ha il suo canale, la sua estensione di tasti e che cosa trasmette (al generatore interno, all'uscita MIDI).

### Parti e schede PLG

Le parti e i parametri delle schede Plug-in (PLG) sono gestiti in base alla documentazione Yamaha. Non è stato possibile provarli su uno strumento con le schede: l'editor lo segnala.
