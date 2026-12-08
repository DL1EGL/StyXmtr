# StyXmtr

The rules for working on this code are in [CONTRIBUTING.md](CONTRIBUTING.md); they apply to people and AI assistants alike. Read [ARCHITECTURE.md](ARCHITECTURE.md) for how the parts fit together.

The design rules in CONTRIBUTING.md are binding: use only the tokens and components in `design/`, document every design change in the same commit, and finish every user-interface change with `python -I design/check_tokens.py`, which must end with "All consistent". Report its result in one sentence. If a request conflicts with the design documentation, name the conflict and ask instead of deviating quietly.
