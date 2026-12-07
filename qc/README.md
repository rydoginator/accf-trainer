# Trainer gameplay QC

Start from the repository root with `node qc/server.js`, then open <http://127.0.0.1:8765/>. Python 3 is required; `python qc/server.py` starts the same portal directly. Use `--port` for a different local port and `--database` for a separate SQLite file.

Choose the game revision, build label, and platform. Record expected and actual behavior, plus reproducible steps, for the cases you actually test. Untested is the default. Save a session to retain its result, or open a previous session to review it and save a new one. Export is optional and happens only on request.

The server listens on loopback. The database is local to `qc/data/qc.sqlite3` and ignored by Git. Do not include private saves or generated result files in release ZIPs.
