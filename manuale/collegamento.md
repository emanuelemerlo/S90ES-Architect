# Collegare lo strumento

## I cavi

=== "Cavo USB (consigliato)"

    Dalla presa **USB TO HOST** dello strumento a una presa USB del computer. Il cavo USB è più veloce del MIDI e porta più porte su un solo cavo; con l'S90 ES porta solo MIDI, non audio.

    Sullo strumento: [UTILITY] → [F5] MIDI → [SF4] OTHER → **MIDI IN/OUT = USB**.

=== "Interfaccia MIDI"

    **MIDI OUT** dello strumento → ingresso dell'interfaccia; uscita dell'interfaccia → **MIDI IN** dello strumento.

    Sullo strumento: [UTILITY] → [F5] MIDI → [SF4] OTHER → **MIDI IN/OUT = MIDI**.

Ricorda il **Device Number** dello strumento: [UTILITY] → [F5] MIDI → [SF1] CH → **DeviceNo**. L'app deve usare lo stesso, altrimenti lo strumento ignora i messaggi di sistema (SysEx) e l'app non riesce a leggere né a scrivere i suoni.

!!! tip "Prima di collegare il cavo USB"
    Come raccomanda Yamaha: collega il cavo prima di accendere lo strumento, e aspetta qualche secondo tra lo spegnimento e la riaccensione o tra lo scollegamento e il ricollegamento del cavo.

## La finestra Collegamento MIDI

Fai clic sull'**indicatore** in alto a destra (dice *Offline*, *Online · S90 ES*, *Simulatore*…).

![Collegamento MIDI](img/collegamento.png){ .schermata }

| Campo o comando | A che cosa serve |
| --- | --- |
| **Dall'S90 ES (MIDI IN)** | La porta da cui arrivano i messaggi dello strumento. Con il cavo USB è la prima porta dello strumento. |
| **Verso l'S90 ES (MIDI OUT)** | La porta da cui l'app manda i messaggi allo strumento. |
| **Device Number** | Deve coincidere con quello dello strumento ([UTILITY] → [F5] MIDI → [SF1] CH → DeviceNo). |
| **Trova l'S90 ES** | Prova le porte una per una e sceglie quelle da cui risponde un S90 ES. |
| **Prova collegamento** | Chiede allo strumento di presentarsi e dice se risponde. |
| **Aggiorna elenco** | Rilegge le porte del sistema, per esempio dopo aver collegato il cavo. |
| **Allinea allo strumento** | Legge che cosa è scelto sullo strumento (modo, programma) e lo mostra sul pannello e nell'editor. |
| **Canale di tastiera e programmi** | Il canale su cui la tastiera dell'app suona e su cui partono i cambi di programma. In Voice e Performance lo strumento ascolta un solo canale (BasicRcvCh), in Multi sedici. |
| **Ingresso e uscita ausiliari** | Facoltativi: una tastiera o un controller esterno (vedi sotto). |
| **Ricollega all'avvio dell'applicazione** | Al prossimo avvio l'app si ricollega da sola alle stesse porte. |
| **Segui lo strumento** | I programmi scelti e le note suonate sullo strumento si vedono nell'app. |
| **Intervallo tra messaggi SysEx** | Pausa tra un blocco di dati e il successivo. Aumentala se lo strumento perde dati durante i trasferimenti. |

Le porte si ricordano **per nome**, anche se il sistema ne cambia l'ordine.

### Come l'app riconosce lo strumento

```mermaid
sequenceDiagram
    actor Tu
    participant App as S90ES Architect
    participant S90 as S90 ES
    Tu->>App: Trova l'S90 ES (o Prova collegamento)
    loop per ogni coppia di porte
        App->>S90: Identity Request
        alt risponde un S90 ES
            S90-->>App: Identity Reply (Yamaha, modello, versione)
            App-->>Tu: Online · S90 ES
        else nessuna risposta entro il tempo
            App-->>App: prova la porta successiva
        end
    end
    opt nessuna porta risponde
        App-->>Tu: Offline, con il motivo
    end
```

Collegata, l'app ripete di tanto in tanto la domanda per accorgersi se lo strumento viene spento o scollegato.

## Gli stati del collegamento

| Indicatore | Che cosa significa | Che cosa puoi fare |
| --- | --- | --- |
| **Online · S90 ES** | Lo strumento risponde. | Tutto. |
| **Online · instabile** | Alcune richieste restano senza risposta o arrivano dati incompleti. | Ascolto, invio all'edit buffer e ricezione. Le scritture in memoria (Store, trasmissione di banchi) sono spente: si possono forzare solo con una conferma esplicita, per quella volta. |
| **Verifica…** | L'app sta controllando le porte. | Aspetta qualche secondo. |
| **Simulatore** | L'app è collegata al simulatore interno. | Provare tutto senza strumento. |
| **Lavori offline** | Hai scelto di non mandare nulla allo strumento. | Preparare librerie e suoni; l'app continua a mostrare quello che arriva dallo strumento. |
| **Offline** | Nessuno strumento risponde. | Tutto ciò che non richiede lo strumento (vedi sotto). |

### Lavorare offline

Offline l'app non perde nulla: le modifiche restano nell'app e si salvano su file o in libreria. I comandi che richiedono lo strumento restano **visibili ma spenti**, con il motivo nel suggerimento.

| Funzione | Offline | Online |
| --- | --- | --- |
| Aprire, modificare, salvare librerie e suoni | Sì | Sì |
| Catalogo Suoni: importare, cercare, organizzare | Sì | Sì |
| Ascoltare un suono (invio all'edit buffer) | No | Sì |
| Ricevere dallo strumento | No | Sì |
| Store e trasmissione di banchi | No | Sì, con conferma |
| Tasti, cursori e dial del pannello | Si muovono ma non suonano | Sì |
| MIDI Player verso lo strumento | No | Sì |

Quando lo strumento torna, l'app **non scrive mai da sola** nella sua memoria. Se l'editor aperto ha modifiche e lo strumento nel frattempo ha un'altra versione, l'app chiede quale tenere: *Ripristina sullo strumento* (manda quella dell'app all'edit buffer) o tieni quella dello strumento.

## L'allineamento all'avvio

Collegata, l'app **si allinea allo strumento**: scopre il modo (VOICE, PERFORM, MULTI, MASTER) e il programma scelti, li mostra sul pannello e carica il suono nell'editor del suo tipo. Lo stesso fa **Allinea allo strumento**.

Lo strumento non dice in che modo si trova, ma risponde con i dati in modifica (l'*edit buffer*) solo per il modo in cui è: l'app chiede i tipi uno dopo l'altro, e il primo che risponde rivela il modo.

```mermaid
sequenceDiagram
    participant App as S90ES Architect
    participant S90 as S90 ES
    App->>S90: Dump Request: edit buffer del Master
    alt lo strumento è in MASTER
        S90-->>App: Bulk Dump del Master
    else nessuna risposta
        App->>S90: Dump Request: edit buffer della Voice
        alt è in VOICE
            S90-->>App: Bulk Dump della Voice
        else nessuna risposta
            App->>S90: poi Drum Kit, Performance, Multi
            S90-->>App: Bulk Dump del tipo scelto
        end
    end
    App->>App: confronta con la copia dello strumento e trova la posizione
    App-->>App: pannello ed editor allineati
```

Poi l'app **segue lo strumento**:

- quando scegli un programma sullo strumento (arriva un Program Change), dopo un attimo rilegge che cosa è scelto;
- in **MASTER** lo strumento non trasmette i cambi di master, quindi l'app ricontrolla ogni secondo e mezzo;
- durante la riproduzione del [MIDI Player](player.md) queste letture si sospendono.

Tutti questi scambi si vedono nel [monitor MIDI](impostazioni.md#monitor-midi).

## Il simulatore

Nell'elenco delle porte c'è **S90 ES Simulator**: un S90 ES finto dentro l'app, che risponde come lo strumento vero (identità, edit buffer, memoria, cambi di modo e di programma). Serve per provare l'app senza strumento; non produce suoni.

## Tastiera o controller esterno

Puoi collegare una seconda tastiera MIDI o un controller all'**ingresso ausiliario**:

- **Suona l'S90 ES sul suo canale con la tastiera esterna**: le note arrivano allo strumento sul canale scelto per la tastiera;
- **Inoltra tutto all'uscita ausiliaria (MIDI Thru)**: quello che arriva passa anche all'uscita ausiliaria, per esempio verso un altro modulo.
- **Le sue manopole e i suoi slider muovono i parametri dell'editor in vista**: volume (CC 7), pan (10), reverb (91), chorus (93), cutoff (74), risonanza (71), attacco (73) e rilascio (72) cambiano i parametri del suono aperto nell'editor, come se muovessi i cursori: nella voce e nel drum kit quelli comuni, in performance quelli della parte scelta, nel multi quelli della parte sul canale del controller. Con **Dal vivo** acceso il cambiamento arriva subito allo strumento. Mentre un editor con un suono è in vista, questi controller non vanno allo strumento così come sono; altrove sì.
