# Come leggere i diagrammi

Il manuale usa due tipi di diagramma.

## Flussi a corsie

Descrivono una procedura dall'inizio alla fine, nello stile dei diagrammi di processo (BPMN). Ogni **corsia** è chi fa il passo:

- **Tu**: quello che fai nell'app o sullo strumento;
- **App**: quello che S90ES Architect fa da sola;
- **S90 ES**: quello che succede nello strumento.

```mermaid
flowchart LR
    subgraph U[Tu]
        A([Inizio]) --> B[Un passo che fai tu]
        B --> C{Una scelta}
    end
    subgraph A2[App]
        D[Un passo dell'app]
    end
    subgraph S["S90 ES"]
        E[(Memoria dello strumento)]
    end
    C -- sì --> D
    C -- no --> F([Fine])
    D --> E
```

| Simbolo | Significato |
| --- | --- |
| Rettangolo arrotondato | Inizio o fine del flusso |
| Rettangolo | Un passo |
| Rombo | Una scelta: le frecce dicono che cosa succede in ciascun caso |
| Cilindro | Dati che restano: la memoria dello strumento, un file, la copia dello strumento |

## Diagrammi di sequenza

Mostrano i **messaggi** che passano tra te, l'app e lo strumento, dall'alto in basso nell'ordine in cui avvengono. Servono a capire che cosa arriva davvero allo strumento e perché a volte bisogna aspettare una risposta.

```mermaid
sequenceDiagram
    actor Tu
    participant App as S90ES Architect
    participant S90 as S90 ES
    Tu->>App: Un comando
    App->>S90: Un messaggio MIDI
    S90-->>App: La risposta
    App-->>Tu: Il risultato sullo schermo
```

- Freccia piena: un comando o un messaggio inviato.
- Freccia tratteggiata: una risposta.
- I riquadri **alt** e **opt** contengono i casi che si verificano solo a certe condizioni; **loop** un passo che si ripete.

I nomi dei messaggi MIDI (Program Change, Bulk Dump, Parameter Change…) sono quelli del manuale dello strumento e della sua Data List. Il [Glossario](glossario.md) li spiega.
