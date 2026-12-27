#!/usr/bin/env python3
"""hygiene.py — repository checks that must hold for a public repo (run in CI):

  * bin/MD5SUMS matches the files in bin/, and tools/merakiplus.py BIN_MD5 matches bin/MD5SUMS;
    BIN_SHA256 / AUDIO_SHA256 cover the same files as BIN_MD5 / AUDIO_MD5 and match them
  * no vendor firmware/binaries: the only ELF/Mach-O files tracked are our builds in bin/
  * no personal paths, private IP addresses (other than documented placeholders), MAC addresses
  * sim/fixtures/config.json carries placeholder Wi-Fi credentials only
  * audio/ holds exactly our own generated sounds (tools/merakiplus.py AUDIO_MD5; tools/gen_audio.py --check runs in
    ./build.sh) and no audio/video file of any other origin is tracked (no vendor .mp3/.mp4 — docs/audio.md)
  * the pre-rename identifier (tools/merakiplus.py LEGACY_ID) appears nowhere — not in file names,
    text or binaries — except inside the "legacy-compat" block of tools/merakiplus.py
  * bin/merakiplus_snd NEEDs libpthread.so.0 and its source dlopen()s libpthread.so.0 RTLD_GLOBAL before libmi_common.so
    (the display's libmi_common.so uses sem_post & co. without NEEDing libpthread — docs/audio.md §3)
  * no quoted ARM instructions (disassembly listings or fragments) in Markdown/text docs: stock firmware behaviour is
    described in prose or pseudocode with flash/RAM addresses only
  * every trust anchor (tools/sign_release.py TRUST_ANCHORS) is owned by the repository owner in .github/CODEOWNERS
  * workflows: actions pinned to commit SHAs, no pull_request_target/workflow_run, read-only default token, no persisted
    checkout credentials, contents: write only in release.yml's publish job; Dependabot for github-actions
  * third_party/bearssl is upstream commit 7bea48e UNMODIFIED: the git tree hashes of src/ and inc/ and the blob hashes
    of LICENSE.txt / README.txt (computed from the working tree) equal upstream's; nothing else is in third_party/;
    .gitattributes marks it linguist-vendored; THIRD-PARTY-NOTICES carries BearSSL's license and LICENSE points to it

  * NFC key material (docs/nfc-plan.md §9.4): no tag dump (.mct/.mfd/.nfc) or nfc.key outside tests/fixtures/nfc/;
    every ciphertext there decrypts under one of the PUBLISHED test keys (tools/gen_nfc_fixtures.py), which proves no
    fixture was made with the real key; the helper source holds no 16-byte key-like constant outside its marked public
    test-vector block
  * the launcher rule (docs/ota-plan.md §5.6): LAUNCHER in tools/sign_release.py is src/merakiplus_boot.c's version, and
    LAUNCHERS lists bin/merakiplus_boot

    python3 tests/hygiene.py --trust-anchors CHANGED.txt   advisory: list changed trust anchors (CI warning), exit 0
"""
import hashlib
import json
import os
import pathlib
import re
import subprocess
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))
import merakiplus  # noqa: E402
import sign_release  # noqa: E402

if len(sys.argv) == 3 and sys.argv[1] == "--trust-anchors":
    # CI (ci.yml `changes`): advisory warning for the reviewer when a change touches a trust anchor. Never fails.
    changed = [ln.strip() for ln in pathlib.Path(sys.argv[2]).read_text().splitlines() if ln.strip()]
    hits = sign_release.trust_anchor_hits(changed)
    for h in hits:
        print(f"::warning file={h}::trust anchor changed: {h} — review this diff line by line (.github/CODEOWNERS)")
    msg = (f"Trust anchors changed: **{len(hits)}** — " + ", ".join(f"`{h}`" for h in hits)) if hits else \
        "Trust anchors changed: none"
    print(msg)
    if os.environ.get("GITHUB_STEP_SUMMARY"):
        with open(os.environ["GITHUB_STEP_SUMMARY"], "a") as f:
            f.write(msg + "\n")
    sys.exit(0)

fails = []


def fail(msg):
    fails.append(msg)
    print("  [FAIL] " + msg)


def tracked():
    try:
        out = subprocess.run(["git", "ls-files", "-z"], cwd=ROOT, capture_output=True, check=True).stdout
        files = [ROOT / f for f in out.decode().split("\0") if f]
        if files:
            return files
    except Exception:
        pass
    skip = {".git", "build", "logs", "__pycache__", "reports"}
    return [p for p in ROOT.rglob("*") if p.is_file() and not (set(p.relative_to(ROOT).parts) & skip)]


files = tracked()

# 1. checksums
sums = {}
for line in (ROOT / "bin/MD5SUMS").read_text().splitlines():
    h, name = line.split(None, 1)
    sums[name.strip()] = h
for name, h in sums.items():
    p = ROOT / "bin" / name
    if not p.is_file():
        fail(f"bin/MD5SUMS lists missing file {name}")
    elif hashlib.md5(p.read_bytes()).hexdigest() != h:
        fail(f"bin/{name} does not match bin/MD5SUMS")
for p in (ROOT / "bin").iterdir():
    if p.name not in sums and p.name not in ("MD5SUMS", "README.md"):
        fail(f"bin/{p.name} is not listed in bin/MD5SUMS")
for name, h in merakiplus.BIN_MD5.items():
    if sums.get(name) != h:
        fail(f"tools/merakiplus.py BIN_MD5[{name}] != bin/MD5SUMS")
# the installer pins SHA-256 for exactly the files it pins md5 for, and both match the files
for tab, ref, sub in ((merakiplus.BIN_SHA256, merakiplus.BIN_MD5, "bin"), (merakiplus.AUDIO_SHA256, merakiplus.AUDIO_MD5, "audio")):
    if set(tab) != set(ref):
        fail(f"tools/merakiplus.py SHA-256 table for {sub}/ lists {sorted(tab)}, md5 table {sorted(ref)}")
    for name, h in tab.items():
        p = ROOT / sub / name
        got = hashlib.sha256(p.read_bytes()).hexdigest() if p.is_file() else None
        if got != h:
            fail(f"tools/merakiplus.py SHA-256 of {sub}/{name} is {h}, the file has {got}")

# 1b. audio/ = exactly AUDIO_MD5 (our own sounds); no other audio/video file anywhere in the repository
adir = ROOT / "audio"
have = {p.name for p in adir.iterdir()} if adir.is_dir() else set()
if have != set(merakiplus.AUDIO_MD5):
    fail(f"audio/ holds {sorted(have)}, expected exactly {sorted(merakiplus.AUDIO_MD5)}")
for name, h in merakiplus.AUDIO_MD5.items():
    p = adir / name
    if p.is_file() and hashlib.md5(p.read_bytes()).hexdigest() != h:
        fail(f"audio/{name} does not match AUDIO_MD5 in tools/merakiplus.py")
MEDIA = re.compile(r"\.(mp3|mp4|aac|m4a|ogg|flac|wav)$", re.I)
for p in files:
    rel = p.relative_to(ROOT).as_posix()
    if MEDIA.search(rel) and not (rel.startswith("audio/") and p.name in merakiplus.AUDIO_MD5):
        fail(f"media file outside our own audio set (vendor audio must never be committed): {rel}")

# 2. binaries only in bin/, no vendor file names anywhere
VENDOR = re.compile(r"(^|/)(demo_v9[^/]*|MEM03_[^/]*\.bin|config\.bin|upgrade\.sh|test\.sh|demo\.sh|[^/]*\.dis)$")
for p in files:
    rel = p.relative_to(ROOT).as_posix()
    head = p.read_bytes()[:4] if p.is_file() else b""
    if head in (b"\x7fELF", b"\xcf\xfa\xed\xfe", b"\xca\xfe\xba\xbe") and not rel.startswith("bin/"):
        fail(f"binary outside bin/: {rel}")
    if VENDOR.search(rel):
        fail(f"vendor-looking file name: {rel}")

# 3. personal data in text files
ALLOWED_IPS = {"192.168.1.50", "192.168.1.100", "192.168.0.0", "10.0.0.0"}
PRIV = re.compile(r"\b(?:192\.168|10\.\d{1,3}|172\.(?:1[6-9]|2\d|3[01]))\.\d{1,3}\.\d{1,3}\b")
MAC = re.compile(r"\b(?:[0-9a-fA-F]{2}:){5}[0-9a-fA-F]{2}\b")
HOME = re.compile(r"/(?:Users|home)/[A-Za-z][\w.-]+/")
# a config-style password / ssid value that is not one of the documented placeholders
CRED = re.compile(r"""["'`](password|ssid)["'`]?\s*[:=]\s*\\?["'`]([^"'`\\<]{3,})""")
CRED_OK = {"ExampleAP", "notarealpw", "TestNet"}
for p in files:
    rel = p.relative_to(ROOT).as_posix()
    if rel.startswith("bin/") or p.suffix in (".png", ".gz"):
        continue
    try:
        t = p.read_text(encoding="utf-8")
    except (UnicodeDecodeError, OSError):
        continue
    for m in PRIV.finditer(t):
        if m.group(0) not in ALLOWED_IPS:
            fail(f"{rel}: private IP address {m.group(0)}")
    for m in MAC.finditer(t):
        fail(f"{rel}: MAC-like address {m.group(0)}")
    for m in CRED.finditer(t):
        if m.group(2).strip() not in CRED_OK and not m.group(2).startswith(("%s", "IKKE")):
            fail(f"{rel}: possible credential {m.group(1)}=…")
    for m in HOME.finditer(t):
        if rel != "tests/hygiene.py":
            fail(f"{rel}: personal path {m.group(0)}")
for p in (ROOT / "bin").iterdir():
    if HOME.search(p.read_bytes().decode("latin-1")):
        fail(f"bin/{p.name} embeds a home-directory path")
    elf = p.read_bytes()
    if elf[:4] == b"\x7fELF" and (b"Homebrew clang" in elf or b"Homebrew LLD" in elf):
        fail(f"bin/{p.name} was built with Homebrew's zig (its .comment differs from the official toolchain "
             "CI uses) — rebuild with the official zig 0.17.1 tarball (bin/README.md)")

# 4. fixture credentials are placeholders
cfg = json.loads((ROOT / "sim/fixtures/config.json").read_text())
if (cfg.get("ssid"), cfg.get("password")) != ("ExampleAP", "notarealpw"):
    fail("sim/fixtures/config.json must keep the placeholder Wi-Fi credentials")

# 5. the pre-rename identifier lives only in the legacy-compat block of tools/merakiplus.py
OLD = merakiplus.LEGACY_ID.encode()
BEGIN, END = b"# BEGIN legacy-compat", b"# END legacy-compat"
for p in files:
    rel = p.relative_to(ROOT).as_posix()
    if OLD in rel.lower().encode():
        fail(f"file name contains the pre-rename identifier: {rel}")
    if not p.is_file():
        continue
    data = p.read_bytes()
    if rel == "tools/merakiplus.py":
        if data.count(BEGIN) != 1 or data.count(END) != 1 or data.index(BEGIN) > data.index(END):
            fail("tools/merakiplus.py: exactly one legacy-compat BEGIN/END block expected")
            continue
        data = data[:data.index(BEGIN)] + data[data.index(END):]
    n = data.lower().count(OLD)
    if n:
        fail(f"{rel}: {n} occurrence(s) of the pre-rename identifier outside the legacy-compat block")

# 6. sound helper: libpthread must be in the global scope before libmi_common.so is loaded (docs/audio.md §3)
def elf32_needed(d):
    import struct
    shoff, = struct.unpack_from("<I", d, 32)
    es, en = struct.unpack_from("<HH", d, 46)
    secs = [struct.unpack_from("<10I", d, shoff + i * es) for i in range(en)]
    dyn = next(s for s in secs if s[1] == 6)                       # SHT_DYNAMIC
    strt = secs[dyn[6]]
    out = []
    for i in range(dyn[5] // 8):
        tag, val = struct.unpack_from("<II", d, dyn[4] + i * 8)
        if tag == 0:
            break
        if tag == 1:                                                   # DT_NEEDED
            o = strt[4] + val
            out.append(d[o:d.index(b"\0", o)].decode())
    return out
need = elf32_needed((ROOT / "bin/merakiplus_snd").read_bytes())
if "libpthread.so.0" not in need:
    fail(f"bin/merakiplus_snd: DT_NEEDED {need} lacks libpthread.so.0 (libmi_common.so needs sem_post & co.)")
src = (ROOT / "src/merakiplus_snd.c").read_text(encoding="utf-8")
ip, ic = src.find('dlopen("libpthread.so.0", RTLD_NOW | RTLD_GLOBAL)'), src.find('dlopen("libmi_common.so"')
if ip < 0 or ic < 0 or ip > ic or src.count("pthread_global();") < 2:
    fail("src/merakiplus_snd.c: libpthread.so.0 must be dlopen()ed RTLD_GLOBAL before libmi_common.so (mi_load + mp3_play)")

# 7. no quoted vendor disassembly in docs: an ARM mnemonic followed by a register / immediate / memory operand
ASM = re.compile(r"(?<![\w.-])(?:ldr|str)(?:b|h|sb|sh|d)?(?:\.w)?\s+(?:r\d|\[)"
                 r"|(?<![\w.-])(?:orrs?|eors?|ands|bics?|cmp|cmn|tst|teq|movs?|movw|movt|mvns?|adds?|subs?|rsbs?"
                 r"|lsls?|lsrs?|asrs?|mul|push|pop|ldm\w*|stm\w*)(?:\.w)?\s+(?:r\d|sp|lr|pc|ip|sb|#|\{)"
                 r"|(?<![\w.-])(?:bl|blx|bx|b(?:eq|ne|hs|lo|hi|ls|ge|lt|gt|le|cs|cc|mi|pl))\s+(?:0x)?[0-9a-f]{3,}\b"
                 r"|\[(?:r\d{1,2}|sb|fp|ip|sp|pc)\s*[,+]", re.I)
for p in files:
    rel = p.relative_to(ROOT).as_posix()
    if p.suffix not in (".md", ".txt"):
        continue
    for i, line in enumerate(p.read_text(encoding="utf-8").splitlines(), 1):
        m = ASM.search(line)
        if m:
            fail(f"{rel}:{i}: looks like quoted ARM disassembly ({m.group(0)!r}) — describe it in prose/pseudocode")

# 8. signing keys (docs/signing.md): the same public keys in keys/*.pub, tools/merakiplus.py TRUSTED_KEYS and
#    src/merakiplus_upd_keys.h; never a private key anywhere in the tree
sys.path.insert(0, str(ROOT / "tools"))
import merakiplus as _mp  # noqa: E402
_pubs = {}
for p in sorted((ROOT / "keys").glob("*.pub")):
    try:
        kid, pk = _mp.signify_blob(p.read_text(encoding="ascii"), 42)
        if hashlib.sha256(pk).digest()[:8].hex() != kid:
            fail(f"{p.name}: key id is not SHA-256(public key)[:8]")
        _pubs[kid] = pk.hex()
    except Exception as e:  # noqa: BLE001
        fail(f"keys/{p.name}: not a signify Ed25519 public key ({e})")
_hdr = dict(re.findall(r'\{"([0-9a-f]{16})", "([0-9a-f]{64})"\}', (ROOT / "src/merakiplus_upd_keys.h").read_text()))
if not _pubs or _pubs != _mp.TRUSTED_KEYS or _hdr != _mp.TRUSTED_KEYS:
    fail(f"signing keys differ: keys/ {sorted(_pubs)}, TRUSTED_KEYS {sorted(_mp.TRUSTED_KEYS)}, "
         f"src/merakiplus_upd_keys.h {sorted(_hdr)}")
for p in files:
    if p.suffix not in (".png", ".gz", ".wav") and not p.relative_to(ROOT).as_posix().startswith("bin/") and \
            re.search(rb"-----BEGIN[ ][A-Z ]*PRIVATE[ ]KEY-----|untrusted[ ]comment:[^\n]*secret[ ]key", p.read_bytes()):
        fail(f"{p.relative_to(ROOT)}: contains a private key")

# 9. trust anchors (docs/release-process.md "CI hardening"): every path in tools/sign_release.py TRUST_ANCHORS is owned
#    by the repository owner in .github/CODEOWNERS (last matching rule wins, as on GitHub)
OWNER = "@" + merakiplus.REPO.split("/")[0]
_co = ROOT / ".github" / "CODEOWNERS"
_rules = []
if _co.is_file():
    for ln in _co.read_text().splitlines():
        f = ln.split("#", 1)[0].split()
        if f:
            _rules.append((f[0].lstrip("/"), f[1:]))
else:
    fail(".github/CODEOWNERS is missing")
for a in sign_release.TRUST_ANCHORS:
    owners = None
    for pat, who in _rules:
        if a == pat or (pat.endswith("/") and a.startswith(pat)):
            owners = who
    if not owners or OWNER not in owners:
        fail(f"trust anchor {a} is not owned by {OWNER} in .github/CODEOWNERS")

# 10. workflow hardening must not regress: actions pinned to a full commit SHA, no privileged-on-untrusted triggers,
#     read-only default token, no persisted checkout credentials, contents: write only in release.yml's publish job;
#     Dependabot keeps the pins current
for wf in sorted((ROOT / ".github" / "workflows").glob("*.yml")):
    t, rel = wf.read_text(), wf.relative_to(ROOT).as_posix()
    for m in re.finditer(r"^\s*(?:-\s*)?uses:\s*(\S+)", t, re.M):
        if not re.fullmatch(r"[\w.-]+/[\w./-]+@[0-9a-f]{40}", m.group(1)):
            fail(f"{rel}: action not pinned to a full commit SHA: {m.group(1)}")
    if re.search(r"^\s*(pull_request_target|workflow_run)\s*:", t, re.M):
        fail(f"{rel}: privileged trigger (pull_request_target / workflow_run) — not allowed")
    if not re.search(r"^permissions:\s*\n\s+contents:\s*read\s*$", t, re.M):
        fail(f"{rel}: the workflow-level token must be read-only (permissions: contents: read)")
    n_co = len(re.findall(r"uses:\s*actions/checkout@", t))
    n_pc = len(re.findall(r"^\s*persist-credentials:\s*false", t, re.M))
    if n_co != n_pc:
        fail(f"{rel}: {n_co} checkout(s) but {n_pc} with persist-credentials: false")
    n_w = len(re.findall(r"^\s*contents:\s*write", t, re.M))
    if n_w != (1 if wf.name == "release.yml" else 0):
        fail(f"{rel}: contents: write {n_w}x (only release.yml's publish job may have it, once)")
_dep = ROOT / ".github" / "dependabot.yml"
if not _dep.is_file() or "package-ecosystem: github-actions" not in _dep.read_text():
    fail(".github/dependabot.yml must keep the pinned GitHub Actions up to date (package-ecosystem: github-actions)")

# 11. release notes on the machine: every Unreleased block and every release after 6.25 has a valid
#     "### On the machine" subsection (1..12 bullets, <= 36 ASCII characters) — release.yml publishes it as notes.txt;
#     the UI carries every released one in src/merakiplus_changelog.h (SYSTEM > UPDATES > CHANGELOG)
import release_notes as _rn  # noqa: E402
_cl = (ROOT / "CHANGELOG.md").read_text(encoding="utf-8")
_blocks = re.split(r"(?m)^(?=## )", _cl)
_vt = lambda v: tuple(int(x) for x in v.split("."))
for _b in _blocks:
    _h = _b.splitlines()[0] if _b.startswith("## ") else ""
    _m = re.match(r"## \[(\d+\.\d+(?:\.\d+)?)", _h)
    if _h.startswith("## Unreleased") or (_m and _vt(_m.group(1)) > (6, 25)):
        try:
            _rn.device_lines(_b)
        except _rn.NotesError as e:
            fail(f"CHANGELOG.md '{_h[3:60]}': {e}")
# the UI's built-in changelog matches CHANGELOG.md (tools/gen_changelog_h.py --check)
import gen_changelog_h as _gch  # noqa: E402
if (ROOT / "src/merakiplus_changelog.h").read_text(encoding="utf-8") != _gch.render():
    fail("src/merakiplus_changelog.h differs from CHANGELOG.md — run python3 tools/gen_changelog_h.py")
# the anchors header matches keys/tls/ (tools/gen_anchors.py --check)
import gen_anchors as _ga  # noqa: E402
_fl = re.search(r"/\* (\d{4}-\d{2}-\d{2}) 00:00 UTC", (ROOT / "src/merakiplus_upd_anchors.h").read_text())
import datetime as _dt  # noqa: E402
if not _fl or _ga.render(_dt.datetime.strptime(_fl.group(1), "%Y-%m-%d").replace(tzinfo=_dt.timezone.utc)) != \
        (ROOT / "src/merakiplus_upd_anchors.h").read_text():
    fail("src/merakiplus_upd_anchors.h differs from keys/tls/*.crt — run tools/gen_anchors.py")


# 12. vendored BearSSL = upstream 7bea48e, unmodified. The hashes are git's object ids, computed here from the files on
#     disk (so an uncommitted edit fails too); verify against upstream with
#     `git -C BearSSL rev-parse 7bea48e:src 7bea48e:inc 7bea48e:LICENSE.txt 7bea48e:README.txt`.
#     Updating BearSSL means changing these values in a reviewed commit (third_party/README.md).
BEARSSL_COMMIT = "7bea48e5e850ab4cafbe68d3765cdaba13a86d6f"
BEARSSL_LOCK = {"src": "9893f48d1a2f10322005fe5ec94609274f1fe279", "inc": "c2ce436ef6ad8048fb18294c6464768c3771fb99",
                "LICENSE.txt": "088502032e4308068fb9d6e0aaead59494dcb035", "README.txt": "0cb5288740669690d2a0dea90dd0c3085bd84a8c"}


def _git_obj(kind, data):
    return hashlib.sha1(b"%s %d\0" % (kind, len(data)) + data).digest()


def _git_tree(d):
    """git's tree object id for directory d (regular files 100644/100755, sub-trees; git's name order)"""
    ents = []
    for p in d.iterdir():
        if p.is_symlink():
            raise ValueError(f"symlink {p}")
        if p.is_dir():
            ents.append((p.name + "/", b"40000 " + p.name.encode() + b"\0" + _git_tree(p)))
        else:
            mode = b"100755" if os.stat(p).st_mode & 0o111 else b"100644"
            ents.append((p.name, mode + b" " + p.name.encode() + b"\0" + _git_obj(b"blob", p.read_bytes())))
    return _git_obj(b"tree", b"".join(e for _, e in sorted(ents, key=lambda x: x[0].encode())))


_bs = ROOT / "third_party" / "bearssl"
if sorted(p.name for p in (ROOT / "third_party").iterdir()) != ["README.md", "bearssl"]:
    fail("third_party/ holds only README.md and bearssl/")
elif sorted(p.name for p in _bs.iterdir()) != sorted(BEARSSL_LOCK):
    fail(f"third_party/bearssl/ holds exactly {sorted(BEARSSL_LOCK)} (upstream's inc/, src/, LICENSE.txt, README.txt)")
else:
    for _n, _want in BEARSSL_LOCK.items():
        _p = _bs / _n
        _got = (_git_tree(_p) if _p.is_dir() else _git_obj(b"blob", _p.read_bytes())).hex()
        if _got != _want:
            fail(f"third_party/bearssl/{_n} is not upstream BearSSL {BEARSSL_COMMIT[:7]} (git id {_got[:12]}, upstream "
                 f"{_want[:12]}): it must stay unmodified (third_party/README.md)")
if BEARSSL_COMMIT not in (ROOT / "third_party/README.md").read_text():
    fail(f"third_party/README.md must name the vendored BearSSL commit {BEARSSL_COMMIT}")
_ga_txt = (ROOT / ".gitattributes").read_text() if (ROOT / ".gitattributes").is_file() else ""
if not re.search(r"(?m)^third_party/\*\* linguist-vendored$", _ga_txt):
    fail(".gitattributes must mark third_party/** linguist-vendored (GitHub folds the vendored code in diffs)")
_tpn = (ROOT / "THIRD-PARTY-NOTICES").read_text(encoding="utf-8") if (ROOT / "THIRD-PARTY-NOTICES").is_file() else ""
_norm = lambda t: "\n".join(l.rstrip() for l in t.strip().splitlines())
if _norm((_bs / "LICENSE.txt").read_text()) not in _norm(_tpn) or BEARSSL_COMMIT not in _tpn:
    fail("THIRD-PARTY-NOTICES must carry BearSSL's LICENSE.txt and its commit (MIT: the notice goes with every copy)")
if "Monocypher is NOT used" not in _tpn or "Zig standard library" not in _tpn or "musl" not in _tpn:
    fail("THIRD-PARTY-NOTICES must name the Zig standard library (Ed25519/SHA-256; not Monocypher) and musl")
if "THIRD-PARTY-NOTICES" not in (ROOT / "LICENSE").read_text() or "third_party/" not in (ROOT / "LICENSE").read_text():
    fail("LICENSE's Scope section must point to third_party/ and THIRD-PARTY-NOTICES")

# 13. NFC key material (docs/nfc-plan.md §6, §9.4). The CoffeeSense key is looked up at run time on the owner's machine and
#     is never in the repository — nor is anything made with it (a real tag dump or export is a ciphertext under the real
#     key, i.e. an offline guessing oracle). Tag dumps live only in tests/fixtures/nfc/ and are generated there with the
#     published test keys; a fixture whose ciphertext does not decrypt under one of them cannot be ours.
import gen_nfc_fixtures as _gnf  # noqa: E402
_NFC_FIX = "tests/fixtures/nfc/"
for p in files:
    rel = p.relative_to(ROOT).as_posix()
    if (p.suffix.lower() in (".mct", ".mfd", ".nfc") or p.name == "nfc.key") and not rel.startswith(_NFC_FIX):
        fail(f"{rel}: NFC tag dumps / key files belong only in {_NFC_FIX} (generated with the test key)")
    if p.name == "nfc.key":
        fail(f"{rel}: a key file is never committed")
for p in files:
    rel = p.relative_to(ROOT).as_posix()
    if not rel.startswith(_NFC_FIX) or p.suffix != ".mct":
        continue
    blocks = {}
    sec = ln = 0
    for line in p.read_text().splitlines():
        if line.startswith("+Sector:"):
            sec, ln = int(line[8:]), 0
            continue
        blocks[sec * 4 + ln] = bytes.fromhex(line.replace("-", "0"))
        ln += 1
    payload = b"".join(blocks.get(b, bytes(16)) for b in _gnf.DATA_BLOCKS).split(b"\0")[0]
    try:
        ct = __import__("base64").b64decode(payload, validate=True)
    except Exception:
        ct = b""
    if len(ct) < 16:
        continue                                               # no ciphertext at all (blank / bad Base64 cases)
    def _ours(k):                                              # a JSON object with valid PKCS#7 padding under key k
        pt = _gnf.cbc_decrypt(k, ct[:len(ct) // 16 * 16])
        return pt.lstrip(b" \t\r\n").startswith(b"{") and 1 <= pt[-1] <= 16 and pt.endswith(bytes([pt[-1]]) * pt[-1])
    if not any(_ours(k) for k in _gnf.PUBLIC_TEST_KEYS):
        fail(f"{rel}: its ciphertext does not decrypt under a published test key — never commit a real tag dump")
_KEYLIKE = re.compile(r"[0-9a-fA-F]{32}|\{\s*(?:(?:0x[0-9a-fA-F]{1,2}|\d{1,3}|'(?:\\.|[^'])')\s*,\s*){15,}")
for _f in ("src/merakiplus_nfc.c", "src/merakiplus_nfc_fake.h"):
    _t = (ROOT / _f).read_text() if (ROOT / _f).is_file() else ""
    _t = re.sub(r"(?s)BEGIN PUBLIC TEST VECTORS.*?END PUBLIC TEST VECTORS", "", _t)
    for m in _KEYLIKE.finditer(_t):
        fail(f"{_f}: a 16-byte key-like constant outside the marked public test vectors ({m.group(0)[:12]}…)")

# 14. the launcher rule (docs/ota-plan.md §5.6): someone has decided what a changed launcher means for on-screen updates, and
#     the launcher in bin/ (the last release's, or the one a release PR is about to ship) is in the list later releases accept
_sr = sign_release
_lv = int(re.search(r'^#define LAUNCHER_VERSION "(\d+)"', (ROOT / "src/merakiplus_boot.c").read_text(encoding="utf-8"), re.M).group(1))
if _lv != _sr.LAUNCHER:
    fail(f"src/merakiplus_boot.c is launcher {_lv}, tools/sign_release.py says LAUNCHER = {_sr.LAUNCHER}. Decide: does a release "
         f"work with launcher {_sr.LAUNCHER_MIN} and newer (keep LAUNCHER_MIN), or does it really need launcher {_lv} (raise it: "
         "every owner with an older one then needs a computer)? Then set LAUNCHER")
if not 1 <= _sr.LAUNCHER_MIN <= _sr.LAUNCHER:
    fail(f"tools/sign_release.py: LAUNCHER_MIN {_sr.LAUNCHER_MIN} must be 1..LAUNCHER ({_sr.LAUNCHER})")
_boot = (ROOT / "bin/merakiplus_boot").read_bytes()
_row = (_sr.launcher_version(_boot), hashlib.sha256(_boot).hexdigest())
if _row not in _sr.LAUNCHERS:
    fail(f'bin/merakiplus_boot is missing from LAUNCHERS in tools/sign_release.py: add ({_row[0]}, "{_row[1]}")')

print("HYGIENE: " + ("OK" if not fails else f"{len(fails)} problem(s)"))
sys.exit(1 if fails else 0)
