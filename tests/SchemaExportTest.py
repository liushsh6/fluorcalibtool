"""The exported MCU DDL must recreate the actual QxOrm V2 structure."""
import pathlib
from contextlib import closing
import re
import sqlite3
import subprocess
import sys
import tempfile


def shape(db):
    tables = [r[0] for r in db.execute("SELECT name FROM sqlite_master WHERE type='table' AND name NOT LIKE 'sqlite_%' ORDER BY name")]
    return (db.execute("PRAGMA user_version").fetchone()[0],
            {name: list(db.execute(f"PRAGMA table_info({name})")) for name in tables},
            [(kind, name, table, re.sub(r"\s+", " ", sql.strip()) if sql else None)
             for kind, name, table, sql in db.execute(
                 "SELECT type,name,tbl_name,sql FROM sqlite_master "
                 "WHERE name <> 'sqlite_sequence' ORDER BY type,name")],
            {name: list(db.execute(f"PRAGMA foreign_key_list({name})")) for name in tables})


with tempfile.TemporaryDirectory() as temporary:
    root = pathlib.Path(temporary)
    source, ddl = root / "source.db", root / "schema.sql"
    subprocess.run([sys.argv[1], "--create", str(source)], check=True)
    subprocess.run([sys.executable, sys.argv[2], str(source), str(ddl)], check=True)
    # sqlite3.Connection's context manager commits; it does not close the DB.
    # Explicitly close before TemporaryDirectory removes source.db on Windows.
    with closing(sqlite3.connect(source)) as original, closing(sqlite3.connect(":memory:")) as recreated:
        recreated.executescript(ddl.read_text())
        assert shape(original) == shape(recreated), "exported schema differs from QxOrm"
        with closing(sqlite3.connect(":memory:")) as committed_v2:
            committed_v2.executescript(pathlib.Path(sys.argv[3]).read_text())
            assert shape(original) == shape(committed_v2), \
                "QxOrm schema differs from committed V2 DDL (including column order and constraints)"
print("PASS: QxOrm, exported schema and committed V2 DDL match all ten tables")
