"""All Safe Houses save fixer.

The JSAV container helpers follow the format work of Save Garage by NotHGM.
Based on Save Garage by NotHGM (https://github.com/NotHGM/save-garage).
This is a separate modified tool and not the official Save Garage.
License: GPL-3.0-or-later. See save-fixer/licenses/GPL-3.0.txt and
save-fixer/licenses/SaveGarage-NOTICE.txt.

Close the game, run this app, select the save folder (the folder containing the
SARC dirs), tick one or more saves and choose the story step for EACH save.
A complete backup is made before any save is changed.

The repair is deliberately narrow:
  * remove ActiveContentTags entry 0x0a60b3b1
  * replace Discovery.Discovered entry 0xa69609a4 with the selected chapter's
    original home key
"""
import argparse
import json
import os
from pathlib import Path
import shutil
import struct
import subprocess
import sys
import tempfile
import time

CONTENT_TAGS = 0x8496351d
DISCOVERY = 0x940e954d
BAD_TAG = 0x0a60b3b1
BAD_DISCOVERY = 0xa69609a4
CHAPTERS = {
    1: (0x4fdf20e8, "Chapter 1: Jason's house (Jason's Keys House)"),
    2: (0x25dab739, "Chapter 2: Starlet Motel (Port Gellhorn Motel)"),
    3: (0x33d5374f, "Chapter 3: Bayside Apartment"),
    4: (0x23901020, "Chapter 4: Y Hotel"),
    5: (0xe8e19f36, "Chapter 5: Pegassi Residences penthouse"),
    6: (0xe8e19f36, "Endgame: Pegassi Residences penthouse"),
}
HOME_NAMES = {
    0x4fdf20e8: "Jason's Keys House",
    0x25dab739: "Port Gellhorn Motel",
    0x33d5374f: "Bayside Apartment",
    0x23901020: "Y Hotel",
    0xe8e19f36: "Pegassi Residences",
}


def jsav_load(b):
    """Split a decrypted JSAV into its header, section table, texts and gaps."""
    if b[:4] != b"JSAV":
        raise ValueError("not a decrypted JSAV save")
    n = sum(struct.unpack_from("<II", b, 8))
    ents = [list(struct.unpack_from("<IIIII", b, 16 + 20 * i)) for i in range(n)]
    secs = [b[e[3]:e[3] + e[4]] for e in ents]
    gaps = [b[ents[i][3] + ents[i][4]:ents[i + 1][3]] for i in range(n - 1)]
    end = ents[-1][3] + ents[-1][4]
    return ents, secs, gaps, b[:ents[0][3]], b[end:end + 4]


def jsav_padding(body_end):
    return bytes(2 + (-(body_end + 2)) % 16)


def jsav_build(orig, ents, secs, gaps, head, tail):
    """Rebuild with the same layout, keeping the original minimum length."""
    out = bytearray(head)
    for i, s in enumerate(secs):
        json.loads(s)
        ents[i][3], ents[i][4] = len(out), len(s)
        out += s
        if i < len(secs) - 1:
            out += gaps[i]
    out += tail
    for i, e in enumerate(ents):
        struct.pack_into("<IIIII", out, 16 + 20 * i, *e)
    out += jsav_padding(len(out))
    if len(out) < len(orig):
        out += b"\0" * (len(orig) - len(out))
    return bytes(out)


def section_index(ents, sec_hash):
    for i, e in enumerate(ents):
        if e[0] == sec_hash:
            return i
    raise ValueError("section $0x%08x is missing" % sec_hash)


def read_state(jsav):
    ents, secs, _, _, _ = jsav_load(jsav)
    ct = json.loads(secs[section_index(ents, CONTENT_TAGS)])
    tags = ct["$0x7a47cb05"]["$0x8496351d"]["$0x87fcfc4b"]
    tag_ids = [int(x["$0x964561c1"]["$data"], 16) for x in tags]
    di = json.loads(secs[section_index(ents, DISCOVERY)])
    names = [int(x["$data"], 16) for x in di["$0x7a47cb05"]["$0x940e954d"]["$0x78807d00"]]
    return tag_ids, names


def classify(tags, names):
    bad_tags = tags.count(BAD_TAG)
    bad_names = names.count(BAD_DISCOVERY)
    homes = [HOME_NAMES[h] for h in HOME_NAMES if h in names]
    if bad_tags == 1 and bad_names == 1:
        return "Needs repair: bad tag + bad Discovery home entry"
    if bad_tags == 0 and bad_names == 0 and homes:
        return "Already repaired or clean (" + ", ".join(homes) + ")"
    return "Unexpected state: bad tag x%d, bad Discovery x%d" % (bad_tags, bad_names)


def patch_jsav(jsav, chapter):
    home, chapter_label = CHAPTERS[chapter]
    ents, secs, gaps, head, tail = jsav_load(jsav)
    tags_before, names_before = read_state(jsav)
    bad_tags = tags_before.count(BAD_TAG)
    bad_names = names_before.count(BAD_DISCOVERY)
    if bad_tags == 0 and bad_names == 0 and names_before.count(home):
        raise ValueError("already repaired: this save already has the %s home entry and no bad tag/name" % HOME_NAMES[home])
    if bad_tags != 1:
        raise ValueError("expected one bad active tag, found %d; refusing to edit" % bad_tags)
    if bad_names != 1:
        raise ValueError("expected one bad Discovery entry, found %d; refusing to edit" % bad_names)

    ti = section_index(ents, CONTENT_TAGS)
    ct = json.loads(secs[ti])
    arr = ct["$0x7a47cb05"]["$0x8496351d"]["$0x87fcfc4b"]
    arr = [x for x in arr if int(x["$0x964561c1"]["$data"], 16) != BAD_TAG]
    ct["$0x7a47cb05"]["$0x8496351d"]["$0x87fcfc4b"] = arr
    secs[ti] = json.dumps(ct, separators=(",", ":")).encode("utf-8")

    di = section_index(ents, DISCOVERY)
    dd = json.loads(secs[di])
    arr = dd["$0x7a47cb05"]["$0x940e954d"]["$0x78807d00"]
    changed = 0
    for item in arr:
        if int(item["$data"], 16) == BAD_DISCOVERY:
            item["$data"] = "0x%08x" % home
            changed += 1
    if changed != 1:
        raise ValueError("expected one bad Discovery entry; refusing to edit")
    secs[di] = json.dumps(dd, separators=(",", ":")).encode("utf-8")
    out = jsav_build(jsav, ents, secs, gaps, head, tail)
    tag_ids, names = read_state(out)
    if tag_ids.count(BAD_TAG) or names.count(BAD_DISCOVERY) or not names.count(home):
        raise ValueError("post-edit verification failed")
    return out


def helper_path():
    if getattr(sys, "frozen", False):
        here = Path(getattr(sys, "_MEIPASS", Path(sys.executable).parent))
    else:
        here = Path(__file__).resolve().parent
    for p in (here / "jh-savepack.exe", Path(sys.executable).parent / "jh-savepack.exe", here / "save-fixer" / "jh-savepack.exe"):
        if p.exists():
            return p
    raise FileNotFoundError("jh-savepack.exe is missing from the save fixer folder")


def game_exe(explicit=None):
    candidates = []
    if explicit:
        candidates.append(Path(explicit))
    if os.environ.get("ALLSAFEHOUSES_GAME_EXE"):
        candidates.append(Path(os.environ["ALLSAFEHOUSES_GAME_EXE"]))
    candidates += [
        Path(r"C:\games\Grand Theft Auto VI\game\game_scarlett_master.exe"),
        Path(r"C:\games\Grand Theft Auto VI\larpMoreBetter\bin\game_scarlett_master.exe"),
    ]
    for p in candidates:
        if p.is_file():
            return p
    return None


def run_helper(args):
    p = subprocess.run(args, capture_output=True, text=True)
    if p.returncode != 0:
        txt = (p.stdout or p.stderr or "helper failed").strip()
        raise RuntimeError(txt.splitlines()[-1] if txt else "save helper failed")
    return p.stdout.strip()


def latest_version(slot_dir):
    """Newest saved version of one SARC slot."""
    versions = []
    for v in slot_dir.iterdir():
        if v.is_dir() and v.name.startswith("v") and v.name[1:].isdigit() and (v / "0").is_file() and (v / "1").is_file():
            versions.append((int(v.name[1:]), v.stat().st_mtime, v))
    return max(versions)[2] if versions else None


def saved_slots(save_folder):
    """Every newest SARC save below a profile data folder, saves folder, or save slot."""
    root = Path(save_folder)
    roots = [root]
    if root.name.lower() != "saves":
        saves_children = [p for p in root.iterdir() if p.is_dir() and p.name.lower() == "saves"]
        if saves_children:
            roots = saves_children
    slots = []
    for start in roots:
        root_depth = len(start.parts)
        for current, dirs, _files in os.walk(start):
            cur = Path(current)
            if len(cur.parts) - root_depth >= 6:
                dirs[:] = []
                continue
            keep = []
            for name in sorted(dirs, key=str.lower):
                path = cur / name
                if name.startswith("SARC"):
                    version = latest_version(path)
                    if version is not None:
                        slots.append((path, version, (version / "0").stat().st_mtime))
                    continue
                if not name.startswith("."):
                    keep.append(name)
            dirs[:] = keep
    slots.sort(key=lambda item: (str(item[0].parent).lower(), item[0].name.lower()))
    return slots


def find_latest_sarc(save_slot):
    opts = []
    for sarc_dir, version, mtime in saved_slots(Path(save_slot)):
        opts.append((mtime, sarc_dir.name, version))
    if not opts:
        raise FileNotFoundError("no SARC save found in " + str(save_slot))
    opts.sort(key=lambda x: x[0], reverse=True)
    return opts[0][1], opts[0][2], opts[1:]


def inspect_version(version, helper, game):
    with tempfile.TemporaryDirectory(prefix="ash-inspect-") as td:
        dst = Path(td) / "save.jsav"
        run_helper([str(helper), "unpack", str(game), str(version / "0"), str(dst)])
        return read_state(dst.read_bytes())


def backup_save_folders(save_folder, slot_dirs):
    root = Path(os.environ.get("LOCALAPPDATA", str(Path.home()))) / "AllSafeHousesSaveFixer" / "backups"
    target = root / (Path(save_folder).name + "-" + time.strftime("%Y%m%d-%H%M%S"))
    bump = 1
    while target.exists():
        target = root / ((Path(save_folder).name + "-" + time.strftime("%Y%m%d-%H%M%S")) + "-" + str(bump))
        bump += 1
    target.parent.mkdir(parents=True, exist_ok=True)
    base = Path(save_folder)
    for slot_dir in sorted(set(slot_dirs), key=lambda p: str(p).lower()):
        try:
            rel = slot_dir.relative_to(base)
        except ValueError:
            rel = Path(slot_dir.name)
        if not rel.parts:
            rel = Path(slot_dir.name)
        dest = target / rel
        dest.parent.mkdir(parents=True, exist_ok=True)
        shutil.copytree(slot_dir, dest, copy_function=shutil.copy2)
    return target


def fix_rows(save_folder, rows, helper, game):
    """rows = [(sarc_name, version_dir, chapter)] -> (backup_path, results)."""
    with tempfile.TemporaryDirectory(prefix="ash-fix-") as td:
        td = Path(td)
        staged = []
        for i, (sarc, version, chapter) in enumerate(rows):
            jsav = td / ("save-%d.jsav" % i)
            out0, out1 = td / ("out-%d.0" % i), td / ("out-%d.1" % i)
            run_helper([str(helper), "unpack", str(game), str(version / "0"), str(jsav)])
            fixed = patch_jsav(jsav.read_bytes(), chapter)
            patched = td / ("patched-%d.jsav" % i)
            patched.write_bytes(fixed)
            run_helper([str(helper), "pack", str(game), str(patched), str(version / "0"), str(version / "1"), str(out0), str(out1)])
            check = td / ("check-%d.jsav" % i)
            run_helper([str(helper), "unpack", str(game), str(out0), str(check)])
            tags, names = read_state(check.read_bytes())
            if tags.count(BAD_TAG) or names.count(BAD_DISCOVERY) or not names.count(CHAPTERS[chapter][0]):
                raise RuntimeError(sarc + ": repacked save failed verification")
            staged.append((sarc, version, out0.read_bytes(), out1.read_bytes(), CHAPTERS[chapter][0]))
        backup = backup_save_folders(save_folder, [version.parent.parent for _, version, _ in rows])
        written = []
        try:
            for sarc, version, b0, b1, home in staged:
                old0, old1 = (version / "0").read_bytes(), (version / "1").read_bytes()
                (version / "0").write_bytes(b0)
                (version / "1").write_bytes(b1)
                written.append((version, old0, old1, sarc, home))
        except Exception:
            for version, old0, old1, sarc, home in written:
                (version / "0").write_bytes(old0)
                (version / "1").write_bytes(old1)
            raise
        return backup, [(sarc, version, home) for sarc, version, _, _, home in staged]


def cli(args):
    slot = Path(args.save_slot)
    chapter = args.chapter or int(input("Enter story step 1-6: ").strip())
    if chapter not in CHAPTERS:
        raise SystemExit("invalid chapter")
    sarc, version, _ = find_latest_sarc(slot)
    game = game_exe(args.game_exe)
    if not game:
        raise SystemExit("game_scarlett_master.exe not found; pass --game-exe")
    helper = helper_path()
    tags, names = inspect_version(version, helper, game)
    print("newest save: %s %s" % (sarc, version.name))
    print("state: " + classify(tags, names))
    if args.dry_run:
        return
    backup, done = fix_rows(slot, [(sarc, version, chapter)], helper, game)
    for sarc, version, home in done:
        print("fixed %s %s: home=%s" % (sarc, version.name, HOME_NAMES[home]))
    print("backup: " + str(backup))


def gui():
    import tkinter as tk
    from tkinter import ttk, filedialog, messagebox

    root = tk.Tk()
    root.title("All Safe Houses Save Fixer")
    root.geometry("1280x760")
    root.minsize(1000, 500)
    info = tk.StringVar(value="Close the game before fixing saves. Choose your profile data folder, its saves folder, or a save folder inside it.")
    folder = tk.StringVar()
    state = {"rows": []}
    chosen_game = {"path": game_exe()}

    top = ttk.Frame(root, padding=10); top.pack(fill="x")
    ttk.Label(top, textvariable=info, wraplength=980, justify="left").pack(fill="x")
    bar = ttk.Frame(top); bar.pack(fill="x", pady=(8, 0))
    ttk.Label(bar, text="Save folder:").pack(side="left")
    entry = ttk.Entry(bar, textvariable=folder); entry.pack(side="left", fill="x", expand=True, padx=6)
    ttk.Button(bar, text="Select folder...", command=lambda: choose_folder()).pack(side="left")
    ttk.Button(bar, text="Refresh", command=lambda: scan()).pack(side="left", padx=(6, 0))

    ops = ttk.Frame(root, padding=(10, 0)); ops.pack(fill="x")
    ttk.Button(ops, text="Select all", command=lambda: set_all(True)).pack(side="left")
    ttk.Button(ops, text="Select none", command=lambda: set_all(False)).pack(side="left", padx=6)
    ttk.Label(ops, text="Tick saves and choose a story step for each one.").pack(side="left", padx=12)

    head = ttk.Frame(root, padding=(12, 8, 12, 0)); head.pack(fill="x")
    ttk.Label(head, text="Use", width=5).pack(side="left")
    ttk.Label(head, text="Save", width=11).pack(side="left")
    ttk.Label(head, text="Version / modified", width=30).pack(side="left")
    ttk.Label(head, text="Story step for this save").pack(side="left")

    outer = ttk.Frame(root, padding=(10, 4)); outer.pack(fill="both", expand=True)
    canvas = tk.Canvas(outer, highlightthickness=0); canvas.pack(side="left", fill="both", expand=True)
    sb = ttk.Scrollbar(outer, orient="vertical", command=canvas.yview); sb.pack(side="right", fill="y")
    canvas.configure(yscrollcommand=sb.set)
    listframe = ttk.Frame(canvas); win = canvas.create_window((0, 0), window=listframe, anchor="nw")
    listframe.bind("<Configure>", lambda e: canvas.configure(scrollregion=canvas.bbox("all")))
    canvas.bind("<Configure>", lambda e: canvas.itemconfigure(win, width=e.width))

    bottom = ttk.Frame(root, padding=10); bottom.pack(fill="x")
    fixbtn = ttk.Button(bottom, text="Back up folder and fix selected saves", command=lambda: fix_selected())
    fixbtn.pack(side="left")
    status = tk.StringVar(value="")
    ttk.Label(bottom, textvariable=status).pack(side="left", padx=12, fill="x", expand=True)
    ttk.Label(root, wraplength=980, padding=(12, 2, 12, 8), justify="left",
              text="Save format handling is based on Save Garage by NotHGM (https://github.com/NotHGM/save-garage). This is a separate modified tool and not the official Save Garage.").pack(fill="x")

    def rows():
        return state["rows"]

    def get_game_exe():
        if chosen_game["path"] and Path(chosen_game["path"]).is_file():
            return Path(chosen_game["path"])
        picked = filedialog.askopenfilename(parent=root, title="Find game_scarlett_master.exe",
                                            filetypes=[("game_scarlett_master.exe", "game_scarlett_master.exe"),
                                                       ("Executable files", "*.exe"), ("All files", "*.*")])
        if not picked:
            return None
        path = Path(picked)
        if path.name.lower() != "game_scarlett_master.exe":
            messagebox.showerror("Save Fixer", "Choose game_scarlett_master.exe, not the launcher or another program.")
            return None
        chosen_game["path"] = path
        return path

    def choose_folder():
        start = folder.get() or os.getcwd()
        p = filedialog.askdirectory(initialdir=start, title="Select your profile data folder or save folder")
        if not p:
            return
        folder.set(p); scan()

    def scan():
        state["rows"].clear()
        for w in listframe.winfo_children(): w.destroy()
        p = Path(folder.get())
        if not p.is_dir():
            messagebox.showerror("Save Fixer", "That folder does not exist."); return
        slots = saved_slots(p)
        if not slots:
            status.set("No saves found under this folder.")
            messagebox.showerror("Save Fixer", "No SARC saves found under this folder.\n\nChoose your profile data folder (the folder named after your profile in the data folder), its saves folder, or a save folder inside it.")
            return
        helper, game = helper_path(), get_game_exe()
        if not game:
            status.set("Game executable not selected. No saves were changed.")
            return
        for r, (sarc_dir, version, mtime) in enumerate(slots):
            sarc = sarc_dir.name
            check = tk.BooleanVar(value=False); chap = tk.StringVar(value="")
            rowframe = ttk.Frame(listframe, padding=(0, 3)); rowframe.pack(fill="x")
            cb = ttk.Checkbutton(rowframe, variable=check, width=3); cb.pack(side="left")
            ttk.Label(rowframe, text=sarc, width=25).pack(side="left")
            mt = time.strftime("%Y-%m-%d %H:%M:%S", time.localtime(mtime))
            ttk.Label(rowframe, text="%s   %s" % (version.name, mt), width=30).pack(side="left")
            box = ttk.Combobox(rowframe, textvariable=chap, state="readonly", width=52,
                               values=[""] + ["%d: %s" % (k, CHAPTERS[k][1]) for k in sorted(CHAPTERS)])
            box.pack(side="left", padx=6)
            rowstatus = tk.StringVar(value="checking...")
            ttk.Label(rowframe, textvariable=rowstatus, wraplength=280).pack(side="left", padx=6)
            item = {"sarc": sarc, "version": version, "check": check, "chapter": chap, "status": rowstatus, "frame": rowframe}
            rows().append(item)
            root.update_idletasks()
            try:
                tags, names = inspect_version(version, helper, game)
                text = classify(tags, names); rowstatus.set(text)
                if text.startswith("Needs repair"):
                    check.set(True)
            except Exception as e:
                rowstatus.set("Cannot read: " + str(e)[:100])
        status.set("Found %d saves. Original backups are made automatically before changes." % len(slots))

    def set_all(v):
        for item in rows(): item["check"].set(v)

    def chapter_number(s):
        try: return int(s.split(":", 1)[0])
        except Exception: return None

    def fix_selected():
        selected = [it for it in rows() if it["check"].get()]
        if not selected:
            messagebox.showinfo("Save Fixer", "Tick at least one save."); return
        missing = [it["sarc"] for it in selected if chapter_number(it["chapter"].get()) not in CHAPTERS]
        if missing:
            messagebox.showerror("Save Fixer", "Choose the story step for: " + ", ".join(missing)); return
        if not messagebox.askyesno("Save Fixer", "Fix %d selected save(s)?\n\nA full backup of the affected save folders will be created first.\nMake sure the game is closed." % len(selected)):
            return
        game, helper = get_game_exe(), helper_path()
        if not game:
            status.set("Game executable not selected. No saves were changed."); return
        todo = [(it["sarc"], it["version"], chapter_number(it["chapter"].get())) for it in selected]
        try:
            backup, done = fix_rows(Path(folder.get()), todo, helper, game)
        except Exception as e:
            messagebox.showerror("Save Fixer", "Nothing was written, or the backup was restored:\n" + str(e)); return
        for it in selected:
            it["status"].set("FIXED: restored " + HOME_NAMES[CHAPTERS[chapter_number(it["chapter"].get())][0]])
            it["check"].set(False)
        status.set("Fixed %d save(s). Backup: %s" % (len(done), backup))
        info.set("Done. Start the game, load the fixed save(s), and check the map. Backup: " + str(backup))
        messagebox.showinfo("Save Fixer", "Fixed %d save(s).\n\nBackup:\n%s" % (len(done), backup))

    try:
        canvas.bind_all("<MouseWheel>", lambda e: canvas.yview_scroll(int(-e.delta / 120), "units"))
    except Exception:
        pass
    root.mainloop()


def main():
    if "--save-slot" in sys.argv:
        ap = argparse.ArgumentParser(description="All Safe Houses save fixer command line")
        ap.add_argument("--save-slot", required=True)
        ap.add_argument("--chapter", type=int, choices=sorted(CHAPTERS))
        ap.add_argument("--game-exe")
        ap.add_argument("--dry-run", action="store_true")
        return cli(ap.parse_args())
    gui()


if __name__ == "__main__":
    try:
        main()
    except Exception as e:
        print("Save fixer: " + str(e), file=sys.stderr)
        input("Press Enter to close...")
        raise SystemExit(1)
