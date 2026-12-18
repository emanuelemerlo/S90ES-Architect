# MIDI Player

Il **MIDI Player** suona file MIDI (tipo 0 e tipo 1) sull'S90 ES. È pensato per provare, studiare e suonare dal vivo: loop, tempo, mute e solo, i suoni giusti per ogni brano e una scaletta per la serata.

L'S90 ES ha un suo modo **Sequence Play**, che suona file MIDI Format 0 da una penna USB in una *Chain* di brani, ognuno con il suo Multi. Il MIDI Player porta la stessa idea nell'app, con più controllo e senza il limite del Format 0.

![Il MIDI Player](img/player.png){ .schermata }

## Aprire e suonare un brano

- **Apri…**, oppure **trascina** un file `.mid` sulla pagina.
- Sotto il titolo: formato, tracce, durata, tempo e numero di note.

| Comando | Effetto |
| --- | --- |
| Inizio, misura precedente, **Play/Pausa** (++space++), **Stop**, misura successiva | Il trasporto. Stop torna all'inizio, o all'inizio del loop se è acceso. |
| **Panic** | Zittisce tutto: All Sound Off (taglia anche le code di riverbero e delay), All Notes Off e Reset All Controllers sui 16 canali. Da fermo rimette anche ciò che il brano ha cambiato. C'è anche in alto a destra (**!**), nel menu ⚙ e con ++ctrl+period++, da ogni pagina. |
| Posizione | Misura e movimento (grande, in verde), tempo trascorso e totale, BPM. |

Partendo da un punto qualsiasi, il player manda prima lo stato dei canali in quel punto (banco, programma, controller), così il brano suona come se fosse partito dall'inizio. Stop e Pausa spengono tutte le note e rilasciano i pedali: nessuna nota resta appesa.

### Allo Stop lo strumento torna com'era

Un brano cambia volume, pan, mandate a riverbero e chorus, filtro e voci delle parti, e lo strumento li tiene anche dopo la fine. Con **Allo Stop rimetti lo strumento com'era prima del brano** (in **Suoni del brano**, attiva di default), allo Stop e a fine brano l'app rimette solo ciò che il brano ha cambiato, con i valori del multi di prima: di solito qualche decina di messaggi, che non si notano. Se il brano ha inviato SysEx rimanda il multi intero (circa un secondo; in alto compare la tastierina). Le parti zittite nel mixer restano zittite. La **Pausa** lascia tutto com'è, così il brano riprende identico.

I valori di riferimento sono quelli del multi letto dallo strumento, o del Multi editor se è aperto sullo strumento in **Dal vivo**: le modifiche fatte lì durante l'ascolto restano. Se il multi non è ancora stato letto, l'app rimette solo i controller e lo dice. Il ripristino vale nel modo MULTI, quello che il player usa con **Suoni del brano**.

## Il righello e il loop

![Il righello con il loop](img/player-scaletta.png){ .schermata }

Il righello mostra le **misure**, i **cambi di metro** (per esempio `3/4`, in verde) e il **tratto del loop**.

| Per | Fai così |
| --- | --- |
| Spostarti nel brano | Tocca o fai clic sul righello, oppure trascina. |
| Impostare il loop | Trascina le maniglie **A** e **B**: scattano alla misura più vicina e il loop si accende. Oppure **A qui** e **B qui** alla misura corrente, o **4 misure da qui**. |
| Accendere e spegnere il loop | **Loop**. Accanto, le misure comprese. |

Le maniglie sono grandi apposta, per il tocco su un tablet. All'apertura di un brano **A** è all'inizio e **B** alla fine: il tratto è tutto il brano. L'etichetta di A sta a sinistra della sua linea e quella di B a destra, così non si coprono. Tornando a un brano già aperto nella sessione si ritrova il suo intervallo; il loop riparte spento.

Al giro del loop il player non rimanda banco e programma se non sono cambiati, così lo strumento non ricarica la voce a ogni ripetizione.

## Tempo, trasposizione e MIDI Clock

- **Tempo**: dal 25 al 200 %; doppio clic sul valore per tornare al 100 %.
- **Trasposizione**: ±24 semitoni. La batteria (canale 10) non si traspone.
- **Invia il MIDI Clock**: il player manda anche il clock, con posizione, Start, Continue e Stop. Così l'**arpeggio** dello strumento segue il tempo del brano, se sullo strumento [UTILITY] → MIDI → **MIDI Sync** è impostato su **MIDI**.

- **Suona su**: **S90 ES** oppure **Altra porta**, cioè l'uscita ausiliaria scelta in [Collegamento MIDI](collegamento.md) (un modulo GM, il sintetizzatore del computer). Sull'altra porta il player è un semplice player: note e controlli del file sì, SysEx e suoni dell'S90 ES no, e *I suoni del brano* sono spenti; un avviso lo ricorda. Funziona anche offline.

## I suoni del brano

Ogni brano può impostare lo strumento prima di suonare. È l'equivalente del Multi di ogni passo della Chain dello strumento. Senza i suoni giusti un brano suona con voci che non c'entrano, per questo **alla prima apertura di un brano** una finestra chiede come impostare lo strumento e propone la scelta adatta al file (**Consigliata**).

| Scelta | Che cosa manda | Consigliata quando |
| --- | --- | --- |
| **Suoni del brano (S90 ES)** | Modo Multi, poi i dati S90 ES del file (per esempio il suo Multi) e i suoi cambi di programma. Mai la memoria dei tuoi Multi. | Il file porta dati per l'S90 ES o sceglie voci dei suoi banchi, come i brani demo |
| **GM** | Modo Multi e GM System On: le parti 1–16 sui canali 1–16 con i suoni GM. | Il file è GM o XG, o sceglie i suoni con i numeri GM |
| **Un Multi dello strumento** | Modo Multi e il **Multi USER** scelto. | Il file non sceglie nessun suono |
| **Lascia lo strumento com'è** | Niente: il brano suona con quello che è scelto. | — |

Con **Ricorda per questo brano** (acceso di default) la finestra non torna: la scelta resta legata al file, anche se lo sposti. Se un brano usa **voci utente** la finestra lo dice: suona come l'ha fatto l'autore solo se nello strumento, in quelle posizioni, ci sono le sue voci. Se il file scrive nella memoria utente lo segnala in rosso.

**Mixer del Multi** (o **Mixer della Performance**, se lo strumento è in PERFORM), accanto a Panic, apre nell'editor il mixer delle parti: volumi, pan, mandate e voci si cambiano anche mentre il brano suona. Una barra in alto riporta al player.

Al primo Play il brano parte dopo che l'app ha riletto lo strumento (nella stessa pausa di circa un secondo e mezzo che serve all'impostazione): pannello ed editor mostrano già il Multi del brano.

L'impostazione parte al **primo Play** del brano, oppure subito **all'apertura del brano** (opzione accesa di default) o con **Imposta lo strumento**; non a ogni Play. Per cambiare il suono di una parte modifica il multi nell'[Editor](editor.md#multi).

| Opzione | Effetto |
| --- | --- |
| **Ignora i cambi di programma del file** | Bank Select e Program Change del file non partono: le parti tengono le voci del Multi. Si accende da sola quando scegli un Multi USER. |
| **Ignora volume, pan e mandate effetti del file** | Volume, pan, mandate agli effetti e controlli del timbro (CC 7, 10, 71–74, 91, 93, 94) non partono: resta il mix del Multi. |

```mermaid
sequenceDiagram
    actor Tu
    participant P as MIDI Player
    participant S90 as S90 ES
    Tu->>P: apri il brano (Suoni del brano: Multi USER 005)
    P->>S90: Mode Change: MULTI
    P->>S90: Bank Select 63/65 e Program Change 4
    Tu->>P: Play
    P->>S90: stato dei canali (senza programmi, se ignorati)
    loop fino alla fine del brano
        P->>S90: note e controller, al momento giusto
    end
    P->>S90: note spente, pedali rilasciati
```

### SysEx nel file

Alcuni file contengono messaggi di sistema (SysEx). Il player li riassume sopra il trasporto:

- gli **universali** (GM System On, Master Volume) partono sempre;
- quelli **per l'S90 ES** cambiano impostazioni o memoria dello strumento: partono con **Suoni del brano**, oppure se scegli **Invia**;
- quelli **per altri strumenti** non partono mai.

## Canali, mute e solo

Ogni canale mostra la voce che suona: con **Suoni del brano** quella della parte nel multi del file (per esempio «PRE4 051 Pd:Dark Light»), altrimenti quella scelta dai cambi di programma del file. Il LED verde si accende quando il canale suona.

La colonna dei **Canali**, accanto alla scaletta, mostra per ogni canale usato il nome della traccia, il suono indicato dal file e il numero di note. **Prova** apre il catalogo dei suoni per provare suoni su quel canale mentre il brano suona, senza scrivere in memoria: vedi [Provare i suoni sul tuo brano](catalogo.md#provare-i-suoni-sul-tuo-brano). **M** zittisce il canale, **S** lo mette in solo (con almeno un solo acceso suonano solo i canali in solo); **Togli i solo** li spegne tutti. Le note di un canale zittito si spengono subito. Un clic sulla riga mostra quel canale sulla tastiera.

**Mostra sulla tastiera** sceglie un canale: le sue note si accendono sulla tastiera sotto l'elenco (e sul pannello dello strumento), con un colore diverso da quelle che suoni tu. Utile per imparare una parte.

## La scaletta

Con la scaletta vuota, **Aggiungi i brani dimostrativi** (anche dal menu ⋯) aggiunge *Spectrums* e *The Cleansing* di [JayB](https://www.jaybmusic.net), per gentile concessione dell'autore. Sono adattati per suonare con le voci di fabbrica dell'S90 ES; le versioni di JayB suonano con le sue voci personalizzate.

Il doppio clic (o doppio tocco) su un brano lo apre e lo fa partire; con **Il doppio clic fa partire il brano** spento lo apre soltanto. Togliendo dalla scaletta il brano aperto, il player lo chiude. **Chiudi**, accanto ad **Apri…**, chiude il brano aperto senza toccare la scaletta.

A sinistra, la **scaletta**: i brani da suonare in ordine, ognuno con i suoi suoni.

| Per | Fai così |
| --- | --- |
| Aggiungere brani | **Aggiungi brani…**, oppure trascina i file sulla scaletta. |
| Aprire un brano | Doppio clic. |
| Cambiare l'ordine, togliere | **▲ ▼ ✕** sulla riga. |
| Impostare i suoni di un brano | Aprilo e scegli i **Suoni del brano**: la scaletta li ricorda, con le opzioni di filtro. |
| Andare avanti da soli | **Alla fine, passa al brano successivo**: finito un brano, il player apre il successivo, imposta i suoi suoni e parte dopo poco più di un secondo. |
| Suonare in ordine casuale | **Ordine casuale**: il prossimo brano è scelto a caso tra quelli non ancora suonati. |

In alto: il numero di brani e la durata totale, poi a che brano sei, il tempo trascorso della serata e una barra di avanzamento. La scaletta si salva da sola; con il menu **⋯** la salvi in un file `.s90chain`, ne apri un'altra o ne cominci una nuova. Un file `.s90chain` si apre anche trascinandolo sulla pagina.

```mermaid
flowchart LR
    subgraph U[Tu]
        A([Inizio serata]) --> B[Doppio clic sul primo brano]
        B --> C[Play]
    end
    subgraph P[MIDI Player]
        D[Imposta i suoni del brano] --> E[Suona]
        E --> F{Brano finito}
        F --> G{"Passa al successivo<br/>e ce n'è un altro?"}
        G -- sì --> H[Apre il brano successivo] --> D
        G -- no --> Z([Fine])
    end
    subgraph S["S90 ES"]
        M[Modo Multi, Multi del brano]
    end
    B --> D
    C --> E
    D --> M
```

## Salva per lo strumento

**Salva per lo strumento…** scrive il brano in **Format 0**, l'unico formato che il Sequence Play dell'S90 ES legge da una penna USB. Copia il file sulla penna e suonalo direttamente dallo strumento. I SysEx per altri strumenti vengono tolti.

## Durante la riproduzione

- Le letture periodiche dello strumento (master, arpeggio) si sospendono, per non disturbare il tempo.
- Tutto quello che il player manda si vede nel [monitor MIDI](impostazioni.md#monitor-midi).
- Ricezioni e trasmissioni del Librarian non partono: l'app chiede di fermare prima il player.
- Se lo strumento non è collegato, la riproduzione va avanti ma non si sente nulla, e l'app lo dice.
