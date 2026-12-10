# S90ES Architect

**S90ES Architect** è l'editor e librarian per il sintetizzatore **Yamaha S90 ES**. Con l'app modifichi i suoni dello strumento dal computer, organizzi le memorie in librerie, ritrovi un suono tra migliaia di file e suoni brani MIDI sull'S90 ES.

![Il pannello dello strumento nell'app](img/pannello.png){ .schermata }

## Che cosa puoi fare

| Sezione | A che cosa serve |
| --- | --- |
| [**Tastiera**](pannello.md) | Il pannello dell'S90 ES sullo schermo: modi, banchi, programmi, cursori, arpeggio. Segue quello che fai sullo strumento. |
| [**Editor**](editor.md) | Tutti i parametri di Voice, Drum Kit, Performance, Multi e Master, con l'ascolto dal vivo e lo Store nella memoria. |
| [**Librarian**](librarian.md) | Le librerie (file `.s90es`, oppure `.all` e i file per la penna USB): ricevere, ordinare, copiare e trasmettere i banchi della memoria. |
| [**Catalogo Suoni**](catalogo.md) | Tutti i tuoi file di suoni in un unico archivio, con ricerca, categorie, preferiti, versioni e duplicati. |
| [**MIDI Player**](player.md) | Brani MIDI sull'S90 ES, con loop, tempo, mute e solo, e una scaletta per la serata. |

## Come è organizzato il manuale

Il manuale segue l'impostazione del manuale dello strumento:

1. **Per cominciare**: [installazione](installazione.md), [collegamento](collegamento.md), [come è fatta l'app](concetti.md) e una [guida rapida](guida-rapida.md) con i lavori più comuni.
2. **Riferimento**: una pagina per ogni sezione dell'app, con tutti i comandi.
3. **Aiuto**: [problemi frequenti](problemi.md), [glossario](glossario.md) e la [legenda dei diagrammi](diagrammi.md).

Ogni procedura ha un **flusso a corsie**, che dice chi fa che cosa (tu, l'app, lo strumento). Dove conta che cosa passa sul cavo MIDI c'è anche un **diagramma di sequenza**.

```mermaid
flowchart LR
    T[Tastiera] <--> S[(S90 ES)]
    E[Editor] <--> S
    L[Librarian] <--> S
    C[Catalogo Suoni] --> E
    C --> L
    L --> E
    P[MIDI Player] --> S
```

!!! note "Il manuale dello strumento"
    Questo manuale spiega l'app. Per il significato dei parametri dell'S90 ES (che cosa fa un filtro, come funziona un Master) vale il *Owner's Manual* Yamaha. Nell'app ogni parametro ha comunque una breve descrizione nella striscia in basso.

## Convenzioni

- I comandi dell'app sono in grassetto: **Leggi dallo strumento**.
- I tasti dello strumento sono tra parentesi quadre, come nel manuale Yamaha: [UTILITY], [F5].
- Le scorciatoie da tastiera: ++ctrl+f++.
- Un riquadro *Nota* aggiunge un dettaglio; un riquadro *Attenzione* segnala un'operazione che cambia la memoria dello strumento.

!!! info "Marchi"
    «Yamaha» e «S90 ES» sono marchi di Yamaha Corporation. S90ES Architect è un'applicazione indipendente, non prodotta né approvata da Yamaha.

!!! tip "Il manuale dall'app"
    Nell'app, **F1** (o ⚙ › **Manuale**) apre la pagina di questo manuale che riguarda la scheda in uso.

## Tasti rapidi

| Tasto | Che cosa fa |
| --- | --- |
| ++f1++ | Il manuale, alla pagina della scheda in uso |
| ++ctrl+1++ … ++ctrl+5++ | Le schede: Tastiera, Editor, Librarian, Catalogo Suoni, MIDI Player |
| ++ctrl+comma++ | Impostazioni dell'applicazione |
| ++ctrl+u++ | Impostazioni dello strumento (UTILITY) |
| ++ctrl+shift+m++ | Collegamento MIDI |
| ++ctrl+z++, ++ctrl+y++ | Annulla e ripeti (editor, Librarian, impostazioni dello strumento) |
| ++ctrl+f++ | Cerca nel Librarian |
| ++ctrl+a++, ++esc++ | Seleziona tutto e deseleziona nel Librarian |

Su macOS ++cmd++ al posto di ++ctrl++. I tasti si vedono anche nel menu ⚙.

