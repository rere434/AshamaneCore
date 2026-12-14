#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Character schema test. Only a private embedded MariaDB, no socket. No game data or login."""
from pathlib import Path
import argparse, os, re, subprocess, tempfile
here = Path(__file__).resolve().parent
root = here.parents[2]
parser = argparse.ArgumentParser()
parser.add_argument("--prefix", default="/usr", type=Path, help="MariaDB embedded developer prefix")
args = parser.parse_args()
if not __debug__: raise RuntimeError("Run tests without python -O")
base=args.prefix.resolve()
schema="coa_qa"
scratch=tempfile.TemporaryDirectory()
local=Path(scratch.name)
data=local/"db"
data.mkdir()
exe=local/"embedded"
subprocess.run([os.environ.get("CXX","g++"),"-std=c++14","-I"+str(base/"include/mariadb/server"),
                str(here/"embedded.cpp"),"-L"+str(base/"lib/x86_64-linux-gnu"),"-lmariadbd","-o",str(exe)],check=True)
subprocess.run([str(base/"bin/mariadb-install-db"),"--no-defaults","--basedir="+str(base),
                "--datadir="+str(data),"--skip-test-db","--auth-root-authentication-method=socket"],
               stdout=subprocess.DEVNULL,check=True)
# Use the unchanged production adapter and project loader. This temporary include
# directory contains empty stand-ins only for headers represented by host_fixture.h.
stubs=local/"stubs"
stubs.mkdir()
for name in ("Chat Common Config Creature DatabaseEnv GameTime Item ItemTemplate Log Player "
             "RBAC Random ScriptMgr SpellHistory SpellInfo SpellMgr WorldSession").split():
    (stubs/(name+".h")).write_text("// provided by test host_fixture.h\n")
adapter=local/"adapter"
subprocess.run([os.environ.get("CXX","g++"),"-std=c++17","-Wall","-Wextra","-Werror",
    "-I"+str(stubs),"-I"+str(root/"src/server/scripts/Custom"),"-I"+str(base/"include/mariadb/server"),
    str(here/"adapter.cpp"),"-L"+str(base/"lib/x86_64-linux-gnu"),"-lmariadbd","-o",str(adapter)],check=True)
def run_adapter(mode):
    run=subprocess.run([str(adapter),str(base),str(data),schema,mode],capture_output=True,text=True)
    print(run.stdout.strip(),flush=True)
    if run.returncode: raise RuntimeError(run.stderr)
count = 0
def sql(statement, *, initial=False, reject=0):
    global count
    command=[str(exe),str(base),str(data),"" if initial else schema]
    r=subprocess.run(command, input=statement+"\n",text=True,capture_output=True)
    if reject:
        if r.returncode != 5 or ("SQL#"+str(reject)+":") not in r.stderr: raise RuntimeError(r.stderr or statement[:100])
    elif r.returncode: raise RuntimeError(str(r.returncode)+": "+r.stderr)
    count+=1
    return r.stdout.strip().replace("\t", " ")
with tempfile.TemporaryDirectory() as local_bin:
    driver = Path(local_bin)/"sql_driver"
    subprocess.run([os.environ.get("CXX", "g++"), "-std=c++14", "-Wall", "-Wextra", "-Werror",
                    "-I"+str(root/"src/server/scripts/Custom"), str(here/"sql_driver.cpp"), "-o",str(driver)],check=True)
    queries = dict(line.split("\t",1) for line in subprocess.check_output([driver],text=True).splitlines())
ddl = (root/"sql/base/characters_database.sql").read_text()
table = re.search(r"CREATE TABLE `characters` \(.*?\n\) ENGINE=.*?;", ddl, re.S)
if not table: raise RuntimeError("Could not locate upstream characters schema")
up = (here.parent/"sql/001_characters.up.sql").read_text()
down = (here.parent/"sql/001_characters.down.sql").read_text()
print("Private test schema:", schema)
sql("CREATE DATABASE "+schema,initial=True)  # no IF NOT EXISTS: refuse any collision
try:
    assert sql("SELECT @@skip_networking;") == "1", "QA requires skip-networking"
    print("Database:",sql("SELECT VERSION();"))
    sql(table.group(0))
    sql("INSERT INTO characters(guid,account,name,class,level,taximask) VALUES "
        "(4294967303,17,'CoaMain',1,60,''),(8,17,'CoaDH',12,110,''),(9,17,'CoaLow',1,59,''),"
        "(10,17,'CoaPlain',1,110,'')")
    originals = sql("SELECT guid,account,name,class,level FROM characters ORDER BY guid;")
    assert not sql(queries["probe"])
    run_adapter("missing")
    sql(up); sql(up)
    assert sql(queries["probe"]) == "1"
    sql("ALTER TABLE coa_legion_barbarian CHANGE COLUMN cup_ms cup_old INT UNSIGNED NOT NULL DEFAULT 0")
    assert not sql(queries["probe"])
    run_adapter("incompatible")
    sql("ALTER TABLE coa_legion_barbarian CHANGE COLUMN cup_old cup_ms INT UNSIGNED NOT NULL DEFAULT 0")
    assert sql(queries["probe"]) == "1"
    for k in ("other","dh","low"): sql(queries[k])
    assert sql("SELECT COUNT(*) FROM coa_legion_barbarian") == "0"
    sql(queries["join"])
    assert sql(queries["read"]) == "31 0 0 100 0 0 0 0 0 1"
    sql(queries["join"], reject=1062)
    assert not sql(queries["foreign"])
    sql(queries["foreign_save"])
    assert sql(queries["read"]) == "31 0 0 100 0 0 0 0 0 1"
    sql(queries["save"])
    assert sql(queries["read"]) == "31 705222 0 28 0 0 0 0 2500 2"
    print("Fresh connection: Brutality / Beheader / 28 Energy / revision 2")
    sql(queries["elder"]); sql(queries["save"]) # stale write cannot erase the cooldown
    assert sql(queries["read"]) == "33 705222 92083 100 0 2 500 73000 14500 3"
    print("Fresh connection: Ancestry / Fill Level / 2 cups + 500 ms / ready 73000 / revision 3")
    sql(queries["leave"])
    expected = "0 705222 92083 100 0 0 0 73000 14500 4"
    assert sql(queries["read"]) == expected
    assert sql("SELECT COUNT(*) FROM coa_legion_barbarian") == "1"
    assert sql("SELECT guid,account,name,class,level FROM characters ORDER BY guid;") == originals
    sql(down)
    assert sql("SELECT COUNT(*) FROM coa_legion_barbarian_v1_backup") == "1"
    assert not sql(queries["probe"])
    sql("RENAME TABLE coa_legion_barbarian_v1_backup TO coa_legion_barbarian")
    assert sql(queries["read"]) == expected
    run_adapter("present")
    assert sql("SELECT spec_id,energy,cups,horn_ready_ms>0 FROM coa_legion_barbarian WHERE guid=10") == "33 57 0 1"
    assert sql("SELECT guid,account,name,class,level FROM characters ORDER BY guid;") == originals
finally:
    scratch.cleanup()
print("PASS",count,"single-query MariaDB processes + 3 adapter processes; no worldserver or player login")
