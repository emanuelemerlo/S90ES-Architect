# Installazione e primo avvio

## Sistemi

S90ES Architect è pensata per **Windows, macOS e Linux**, e in seguito per **iPad** e **tablet Android**. La beta è provata su Windows e Linux; le versioni per macOS si compilano in automatico ma sono state provate meno. Le versioni per tablet non esistono ancora.

| Che cosa serve | Note |
| --- | --- |
| Yamaha S90 ES | Collegato con il cavo USB (presa USB TO HOST) o con un'interfaccia MIDI. Senza strumento l'app funziona lo stesso, con il [simulatore](collegamento.md#il-simulatore) o offline. |
| Schermo | Consigliato da 1280 × 720 in su. L'app si adatta alla finestra; le finestre di dialogo non superano mai l'altezza dello schermo. |
| Driver | Per il cavo USB, il driver USB-MIDI di Yamaha per lo strumento. Con un'interfaccia MIDI, il suo driver. |

## Installare la beta

I pacchetti sono nella pagina **Releases** del [repository GitHub](https://github.com/emanuelemerlo/S90ES-Architect/releases).

=== "Windows"

    Scarica `S90ES-Architect-<versione>-windows-x64-setup.exe` e avvialo. Puoi installare l'app solo per te (senza permessi di amministratore) o per tutti gli utenti del computer; l'icona va nel menu Start, e se vuoi anche sul desktop. Per toglierla: **Impostazioni › App › App installate › S90ES Architect › Disinstalla**; le librerie, il catalogo e le impostazioni restano.

    In alternativa c'è la versione **portabile**, `S90ES-Architect-<versione>-windows-x64.zip`: estraila in una cartella a scelta e fai doppio clic su **S90ES Architect.exe**; nel sistema non si installa nulla.

    Windows SmartScreen può avvisare che l'editore è sconosciuto, perché la beta non è firmata: **Ulteriori informazioni › Esegui comunque**.

=== "macOS"

    Scarica `S90ES-Architect-<versione>-macos.dmg`, aprilo e trascina **S90ES Architect** in **Applicazioni**. La beta non è autenticata da Apple: la prima volta, clic destro sull'app › **Apri** › **Apri**, oppure consentila in **Impostazioni di Sistema › Privacy e sicurezza**.

=== "Linux"

    Scarica `S90ES-Architect-<versione>-x86_64.AppImage`, rendilo eseguibile (`chmod +x`, oppure **Proprietà › Consenti l'esecuzione**) e avvialo. Per usare le porte MIDI il tuo utente deve poter usare ALSA (nella maggior parte delle distribuzioni è già così). Su un desktop Wayland (Plasma, GNOME) l'app parte su X11 tramite XWayland, che funziona ovunque; per usare Wayland direttamente avviala con `QT_QPA_PLATFORM=wayland`.

=== "Con pip (tutti i sistemi)"

    Se hai Python 3, l'app si installa anche da [PyPI](https://pypi.org/project/s90es-architect/), lo stesso programma delle release in un pacchetto per pip:

    ```
    pipx install s90es-architect
    ```

    (oppure `pip install s90es-architect` in un ambiente virtuale; per una beta aggiungi `--pip-args=--pre` a pipx o `--pre` a pip). Poi si avvia con il comando `s90es-architect`. Funziona su Windows x64, su Linux x86_64 con glibc 2.35 o successiva e su macOS 12 o successivo; su macOS al primo avvio l'app si estrae in `~/Library/Caches/S90ES Architect`.

    Installata così, l'app non si aggiorna da sola: quando esce una nuova versione lo dice e basta, e si aggiorna con `pipx upgrade s90es-architect` (o `pip install -U s90es-architect`).

!!! note "Dal codice sorgente"
    L'app si può anche compilare dal repository: le istruzioni sono in `README.md`.

## Il primo avvio

1. Compare la schermata con il logo; un clic o un tasto la chiude. Si può spegnere in [Impostazioni](impostazioni.md) (**Mostra il logo all'avvio**).
2. La prima volta, un avviso riassume la [licenza](problemi.md#licenza): gratuita per uso non commerciale.
3. Si apre la scheda **Tastiera** con il pannello dello strumento.
4. In alto a destra l'**indicatore del collegamento** dice *Offline*: fai clic e scegli le porte dello strumento (vedi [Collegare lo strumento](collegamento.md)).
5. Una volta collegata, l'app **si allinea allo strumento**: legge il modo e il programma scelti e li mostra sul pannello e nell'editor.

```mermaid
flowchart LR
    subgraph U[Tu]
        A([Avvio dell'app]) --> B[Clic sull'indicatore Offline]
        B --> C[Scegli le porte o Trova l'S90 ES]
    end
    subgraph AP[App]
        D[Identity Request] --> E{Risponde un S90 ES?}
        E -- sì --> F[Online: allinea pannello ed editor]
        E -- no --> G[Resta offline e dice perché]
    end
    subgraph S["S90 ES"]
        H[Risponde con modello e versione]
    end
    C --> D
    D -.-> H
    H -.-> E
    F --> Z([Pronto])
```

Dal secondo avvio l'app si ricollega da sola alle stesse porte (opzione **Ricollega all'avvio dell'applicazione**) e riapre l'ultima libreria, se l'hai scelto nel Librarian.

## Dove l'app tiene i tuoi dati

| Dati | Dove |
| --- | --- |
| Librerie | `Documenti/S90ES Architect/Librerie`, oppure dove le salvi tu con **Salva con nome…**. Le copie di recupero delle librerie non salvate stanno nella cartella dei dati dell'app, sottocartella `recovery`. |
| Catalogo Suoni | `Documenti/S90ES Architect/Catalogo suoni`, oppure la cartella scelta in [Impostazioni](impostazioni.md) (solo per te o per tutti gli utenti del computer). |
| Copia dello strumento (`strumento.all`) | Nella cartella dei dati dell'app. È l'ultima memoria letta dall'S90 ES (vedi [Come è fatta l'app](concetti.md#nellapp)). |
| Scaletta del MIDI Player | Nella cartella dei dati dell'app, oppure nel file `.s90chain` che salvi tu. |
| Log | Nella cartella dei dati dell'app, sottocartella `logs`. Da [Impostazioni](impostazioni.md) si copia o si salva il log della sessione. |
| Preferenze | Nelle impostazioni del sistema (registro su Windows). |

Il salvataggio di librerie e catalogo è sicuro: l'app scrive prima un file temporaneo, tiene una copia `.bak` e, se qualcosa va storto, ripristina da sola la versione precedente.
