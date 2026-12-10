# Guida rapida

Cinque lavori tipici, dall'inizio alla fine. Ognuno rimanda alla pagina di riferimento per i dettagli.

## 1. Fare una copia di sicurezza della memoria

Prima di tutto il resto: una libreria con tutta la memoria USER dello strumento.

```mermaid
flowchart LR
    subgraph U[Tu]
        A([Inizio]) --> B["Librarian › Nuova…"]
        B --> C["Ricevi dallo strumento…"]
        C --> D[Scegli tutti i banchi, Ricevi]
        F["Salva"] --> Z([Fine])
    end
    subgraph AP[App]
        E[Legge i banchi uno a uno e li mette nella libreria]
    end
    subgraph S["S90 ES"]
        M[(Memoria USER)]
    end
    D --> E
    M -. Bulk Dump .-> E
    E --> F
```

1. Nel **Librarian** premi **Nuova…** e dai un nome con la data, per esempio `Backup 2026-12-05`.
2. Premi **Ricevi dallo strumento…**, scegli tutti i banchi e premi **Ricevi**. Nello strumento non si scrive nulla.
3. **Salva**: la libreria va nella cartella delle librerie come `Backup 2026-12-05.s90es`. Per tenerne una copia anche sulla penna USB dello strumento, **Salva con nome…** in formato `.S7A`.

Dettagli: [Librarian › Ricevere dallo strumento](librarian.md#ricevere-dallo-strumento).

## 2. Modificare il suono che stai suonando e memorizzarlo

```mermaid
flowchart LR
    subgraph U[Tu]
        A([Inizio]) --> B[Scegli il suono sullo strumento]
        C["Editor › Leggi dallo strumento"] --> D[Modifica i parametri]
        D --> E{Ti piace?}
        E -- no --> D
        E -- sì --> F["Store…: scegli la posizione USER"]
    end
    subgraph AP[App]
        G[Carica il suono nell'editor]
        H["Dal vivo: ogni modifica va allo strumento"]
        I[Scrive, rilegge e controlla]
    end
    subgraph S["S90 ES"]
        J[Edit buffer]
        K[(Memoria USER)]
    end
    B --> C
    C --> G
    D --> H --> J
    F --> I --> K
    I --> Z([Fine])
```

1. Scegli il suono sullo strumento o dal pannello dell'app. Se l'app [segue lo strumento](collegamento.md#lallineamento-allavvio) lo carica da sola; altrimenti, nell'**Editor**, premi **Leggi dallo strumento**.
2. Modifica i parametri. Con **Dal vivo** acceso ogni modifica si sente subito sullo strumento.
3. Per confrontare: **Fotografa A**, prova altre modifiche, **Fotografa B**, poi passa tra **A** e **B**.
4. **Store…**, scegli la posizione USER e conferma: l'app scrive, rilegge e controlla.

Che cosa passa sul cavo:

```mermaid
sequenceDiagram
    actor Tu
    participant App as Editor
    participant S90 as S90 ES
    Tu->>App: Leggi dallo strumento
    App->>S90: Dump Request (edit buffer)
    S90-->>App: Bulk Dump
    loop a ogni modifica, con Dal vivo
        Tu->>App: cambi un valore
        App->>S90: Parameter Change
    end
    Tu->>App: Store… in USER1:005
    App->>S90: Bulk Dump verso USER1:005
    App->>S90: Dump Request di USER1:005
    S90-->>App: Bulk Dump di USER1:005
    App-->>Tu: Memorizzato e controllato
```

Dettagli: [Editor](editor.md).

## 3. Trovare un suono nei tuoi file e metterlo nello strumento

1. **Catalogo Suoni › Importa una cartella…**: scegli la cartella con le tue librerie. L'app trova i suoni per l'S90 ES e li raggruppa per libreria (si fa una volta sola).
2. Cerca per nome, commento, libreria o categoria. Con **Suona il suono selezionato** acceso, ogni suono che selezioni va all'edit buffer e lo senti subito sulla tastiera.
3. Trovato il suono:
    - **Scrivi nello strumento…** lo memorizza in una posizione USER, dopo conferma;
    - **Aggiungi a una libreria…** lo mette in una libreria aperta nel Librarian, per trasmetterla dopo;
    - **Modifica** lo apre nell'editor (il catalogo non cambia).

Dettagli: [Catalogo Suoni](catalogo.md).

## 4. Preparare un banco e trasmetterlo

```mermaid
flowchart LR
    subgraph U[Tu]
        A([Inizio]) --> B[Apri o ricevi una libreria]
        B --> C[Riordina, copia, rinomina]
        C --> D["Controlla la libreria…"]
        D --> E["Trasmetti allo strumento…"]
        E --> F{Confermi la sovrascrittura?}
        F -- no --> Z([Fine])
    end
    subgraph AP[App]
        G[Avvisa: voci mancanti, schede PLG]
        H[Scrive le posizioni occupate, rilegge e controlla]
    end
    subgraph S["S90 ES"]
        M[(Memoria USER)]
    end
    D --> G
    F -- sì --> H --> M
    H --> Z
```

1. Fai prima la [copia di sicurezza](#1-fare-una-copia-di-sicurezza-della-memoria).
2. Nel **Librarian** sistema i banchi: trascina, copia e incolla, rinomina. Copiando una performance o un multi, l'app può portare con sé le voci che usa.
3. ⋯ › **Controlla la libreria…**: segnala voci usate che mancano e schede PLG necessarie.
4. **Trasmetti allo strumento…**: scegli i banchi (o **Trasmetti la selezione…** per alcune posizioni), conferma. Le posizioni vuote non si inviano.

Dettagli: [Librarian › Trasmettere allo strumento](librarian.md#trasmettere-allo-strumento).

## 5. Suonare una scaletta di brani

1. **MIDI Player › Aggiungi brani…** (o trascina i file `.mid` sulla scaletta).
2. Per ogni brano scegli i **Suoni del brano**: lascia lo strumento com'è, GM, oppure un Multi USER.
3. Doppio clic sul primo brano e **Play** (o ++space++). Con **Alla fine, passa al brano successivo** la scaletta va avanti da sola.

Dettagli: [MIDI Player](player.md).
