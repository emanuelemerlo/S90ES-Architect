# Come è fatta l'app

Questa pagina spiega le idee che tornano in tutta l'app: i tipi di suono dello strumento, dove stanno, e come l'app li sposta tra il computer e l'S90 ES.

## I tipi di suono e i modi

L'S90 ES ha cinque tipi di programma. Ognuno ha un **modo** sullo strumento e un **editor** nell'app.

| Tipo | Che cos'è | Modo dello strumento |
| --- | --- | --- |
| **Voice** | Un suono, fatto da 1 a 4 *Element* (onda, filtro, inviluppi, LFO). | VOICE |
| **Drum Kit** | Una batteria: ogni tasto ha la sua onda e le sue impostazioni. Si suona dal modo VOICE, con il tasto [DRUM KITS]. | VOICE |
| **Performance** | Fino a 4 voci sovrapposte o divise sulla tastiera, con i loro effetti. | PERFORM |
| **Multi** | 16 parti su 16 canali MIDI, per suonare brani da un sequencer o dal [MIDI Player](player.md). | MULTI |
| **Master** | Un richiamo: sceglie una voce, una performance o un multi, e può dividere la tastiera in 4 zone. | MASTER |

## Dove stanno i suoni

```mermaid
flowchart LR
    subgraph PC["Computer"]
        CAT[("Catalogo Suoni<br/>tutti i tuoi file")]
        LIB[("Libreria<br/>una memoria completa")]
        COPY[("Copia dello strumento<br/>strumento.all")]
        ED["Editor<br/>un suono alla volta"]
    end
    subgraph S90["S90 ES"]
        EB["Edit buffer<br/>il suono in modifica"]
        MEM[("Memoria USER")]
        PRE[("Memoria PRESET<br/>solo lettura")]
    end
    CAT -- "Aggiungi a una libreria" --> LIB
    CAT -- "Apri nell'editor" --> ED
    LIB -- "Modifica" --> ED
    ED -- "Rimetti nella libreria" --> LIB
    ED -- "Invia, Dal vivo" --> EB
    EB -- "Leggi dallo strumento" --> ED
    ED -- "Store" --> MEM
    LIB -- "Trasmetti" --> MEM
    MEM -- "Ricevi" --> LIB
    MEM -. "ogni lettura e scrittura" .-> COPY
```

### Nello strumento

- **Memoria PRESET**: i suoni di fabbrica, che non si possono cambiare. Voci in **PRE1–PRE4** (128 ciascuno) e **GM**; drum kit in **DR PRE** e **DR GM**.
- **Memoria USER**: i tuoi suoni. Voci in **USER1** e **USER2** (128 ciascuno), drum kit in **DR USER** (32), **128 Performance**, **64 Multi**, **128 Master**. Le schede Plug-in (PLG) aggiungono i loro banchi.
- **Edit buffer**: il suono in modifica in quel momento, per il modo scelto. Quello che l'app manda all'edit buffer **si sente subito ma non resta**: per conservarlo serve lo **Store** in una posizione USER.

### Nell'app

- **Libreria**: una memoria USER completa in un file. Il formato dell'app è `.s90es` e tiene anche i commenti; l'app apre e salva anche i file Total Library `.all` e i file che lo strumento carica da una penna USB (`.S7A`, `.S7V`, `.S7E`). Puoi tenerne aperte più insieme. Vedi [Librarian](librarian.md).
- **Copia dello strumento**: l'app ricorda l'ultima memoria USER letta dall'S90 ES e la ricarica a ogni avvio. Così il pannello mostra subito i nomi veri delle tue memorie, anche quando cambi modo sullo strumento. Si aggiorna da sola a ogni lettura o scrittura; per rileggerla tutta c'è ⋯ › **Aggiorna la copia** nel [Librarian](librarian.md#la-copia-dello-strumento) (circa 3 minuti).
- **Catalogo Suoni**: un archivio di tutti i tuoi file di suoni, con ricerca e categorie. Riconosce lo stesso suono anche quando sta in file diversi o ha nomi diversi.

## Invio, Store e trasmissione

Tre modi diversi di mandare un suono allo strumento, con effetti diversi:

| Comando | Dove arriva | Resta dopo aver cambiato programma? |
| --- | --- | --- |
| **Invia** (e **Dal vivo**, mentre modifichi) | Edit buffer | No: è un ascolto |
| **Store…** dall'editor | Una posizione della memoria USER | Sì |
| **Trasmetti allo strumento…** dal Librarian | Banchi interi o posizioni scelte della memoria USER | Sì |

!!! warning "Scrivere nella memoria dello strumento"
    Store e trasmissione **sostituiscono** quello che c'è in quelle posizioni dello strumento, e non si torna indietro dallo strumento. Prima di trasmettere banchi interi, ricevili in una libreria e salvala: è la tua copia di sicurezza. L'app lo ricorda nella conferma, dopo la scrittura rilegge ogni posizione e controlla che sia arrivata giusta.

## Online e offline

L'app funziona anche senza strumento: tutto ciò che riguarda file, librerie e catalogo è sempre disponibile. Ascolto, lettura e scrittura nello strumento richiedono il collegamento. Vedi [Lavorare offline](collegamento.md#lavorare-offline).

## Le schede dell'app

| Scheda | Pagina del manuale |
| --- | --- |
| **Tastiera** | [Tastiera (pannello dello strumento)](pannello.md) |
| **Editor** | [Editor](editor.md) |
| **Librarian** | [Librarian](librarian.md) |
| **Catalogo Suoni** | [Catalogo Suoni](catalogo.md) |
| **MIDI Player** | [MIDI Player](player.md) |

In alto a destra ci sono **Lavora offline**, l'indicatore del collegamento e ⚙ per le [Impostazioni](impostazioni.md). Durante un trasferimento lungo con lo strumento (letture e scritture di banchi, Store, copia di sicurezza) compare accanto una tastierina con i tasti che si accendono in onda (passandoci sopra, una frase e i dati passati): finché resta accesa lo strumento può rispondere in ritardo a tasti e note, ed è normale. La stessa tastierina, in verde e con un tasto che va avanti e indietro, compare anche all'avvio mentre l'app legge il catalogo dei suoni o ne controlla i file: l'app si usa già, il catalogo arriva tra un attimo. In basso, la barra di stato: a sinistra **MIDI ▸** (apre il [monitor MIDI](impostazioni.md#monitor-midi)) con il modo e il programma dello strumento, a destra gli avvisi dell'app.
