# How to read the diagrams

The manual uses two kinds of diagram.

## Swimlane flows

They describe a procedure from start to finish, in the style of process diagrams (BPMN). Each **lane** is whoever performs the step:

- **You**: what you do in the app or on the instrument;
- **App**: what S90ES Architect does by itself;
- **S90 ES**: what happens in the instrument.

```mermaid
flowchart LR
    subgraph U[You]
        A([Start]) --> B[A step you take]
        B --> C{A choice}
    end
    subgraph A2[App]
        D[A step of the app]
    end
    subgraph S["S90 ES"]
        E[(Instrument memory)]
    end
    C -- yes --> D
    C -- no --> F([End])
    D --> E
```

| Symbol | Meaning |
| --- | --- |
| Rounded rectangle | Start or end of the flow |
| Rectangle | A step |
| Diamond | A choice: the arrows say what happens in each case |
| Cylinder | Data that stays: the instrument's memory, a file, the copy of the instrument |

## Sequence diagrams

They show the **messages** that travel between you, the app and the instrument, from top to bottom in the order they happen. They help to understand what really reaches the instrument and why sometimes a reply has to be awaited.

```mermaid
sequenceDiagram
    actor You
    participant App as S90ES Architect
    participant S90 as S90 ES
    You->>App: A command
    App->>S90: A MIDI message
    S90-->>App: The reply
    App-->>You: The result on screen
```

- Solid arrow: a command or a message sent.
- Dashed arrow: a reply.
- The **alt** and **opt** boxes contain cases that happen only under certain conditions; **loop** a step that repeats.

The names of the MIDI messages (Program Change, Bulk Dump, Parameter Change…) are those of the instrument's manual and its Data List. The [Glossary](glossario.md) explains them.
