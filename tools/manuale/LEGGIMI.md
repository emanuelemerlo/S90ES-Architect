# Manuale utente

Il manuale è in `manuale/` (Markdown), configurato in `mkdocs.yml` per GitHub Pages con MkDocs Material.

- Anteprima: `pip install "mkdocs>=1.6,<2" "mkdocs-material>=9.5,<10"`, poi `mkdocs serve` e http://127.0.0.1:8000.
- Compilazione: `mkdocs build --strict` (sito in `build/manuale`). Il workflow `Manuale` la esegue a ogni modifica e allega il sito; la pubblicazione su Pages si attiverà nel repository pubblico.
- Schermate: `tools/manuale/schermate.sh [cartella di build]` rigenera `manuale/img/*.png` dall'app (italiano, simulatore, nessuna finestra). Va rilanciato quando cambia l'interfaccia.
- Diagrammi: blocchi ```` ```mermaid ```` (flussi a corsie con `subgraph` per Tu, App, S90 ES; diagrammi di sequenza). GitHub li mostra anche aprendo i file nel repository.
- Lingua: italiano. Per l'inglese si aggiungerà il plugin `mkdocs-static-i18n` con le pagine `*.en.md`.
