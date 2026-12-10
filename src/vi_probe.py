#!/usr/bin/env python3
"""
vi_probe.py - weapon-wheel probe for GTA VI (PPSA38500 01.002.001) through ps5debug-NG.

Runs on your PC. Needs only Python 3.8+ (no extra packages) and ps5debug-NG running on the PS5.

  python vi_probe.py <PS5 IP>              guided test (asks you to do 4 short steps), writes vi_probe_report.json
  python vi_probe.py <PS5 IP> weapon       finds where the game keeps the weapon in your hand and records the code
                                           that changes it (5 short steps), writes vi_probe_weapon.json
  python vi_probe.py <PS5 IP> zone         compares your character outside / inside the no-weapon area (also flags the
                                           game sets again every frame) and records who sets them, writes vi_probe_zone.json
  python vi_probe.py <PS5 IP> rules        the area rules on your character outside / in the house, and the code that
                                           reads them when you open the weapon wheel, writes vi_probe_rules.json
  python vi_probe.py <PS5 IP> force        in the house, puts values back the way they are outside, one group at a
                                           time, and asks you if the gun can be picked; writes vi_probe_force.json
  python vi_probe.py <PS5 IP> gzone        like zone, but on the game's global data (68 MB), and records who writes
                                           what is set only in the house, writes vi_probe_gzone.json
  python vi_probe.py <PS5 IP> equip        records the code that asks for the pistol when you pick it in the wheel,
                                           writes vi_probe_equip.json
  python vi_probe.py <PS5 IP> holster      records the code that puts the gun away when you walk into the house
                                           area with it drawn, writes vi_probe_holster.json
  python vi_probe.py <PS5 IP> wtable       the weapon job's request tables outside / walking in / inside the house,
                                           read only (no breakpoints), writes vi_probe_wtable.json
  python vi_probe.py <PS5 IP> sglob        the scripts' shared variables outside / inside / outside the house area,
                                           read only (no breakpoints), writes vi_probe_sglob.json
  python vi_probe.py <PS5 IP> reqwatch     (with vi-patch-branchtrace6.elf loaded) records the code that sets the
                                           "equip request" flag when you pick a weapon, writes vi_probe_reqwatch.json
  python vi_probe.py <PS5 IP> cyclecond    the shot-cycle condition's inputs and answers outside vs inside the building
                                           (2 steps; turn the Shot-cycle patch OFF first), writes vi_probe_cyclecond.json
  python vi_probe.py <PS5 IP> animrate     the shoot clip timer (rate, time, state) outside vs inside the building with
                                           the trigger held (2 steps), writes vi_probe_animrate.json
  python vi_probe.py <PS5 IP> dispatch     whether the aim action's shot sender passes the fire message on, outside vs
                                           inside the building (4 steps), writes vi_probe_dispatch.json
  python vi_probe.py <PS5 IP> shootpath    which forks of the aim action's shoot decision run outside vs inside the
                                           building with the trigger held (6 steps), writes vi_probe_shootpath.json
  python vi_probe.py <PS5 IP> firestate    the gun's fire-state flags while the trigger is held, outside vs inside the
                                           building (3 steps), writes vi_probe_firestate.json
  python vi_probe.py <PS5 IP> shotwatch    where a trigger press that does not fire stops, outside vs inside the
                                           building (2 steps), writes vi_probe_shotwatch.json
  python vi_probe.py <PS5 IP> doorwatch    who makes the request that puts the gun away at the building door, and whether
                                           picking the pistol inside makes one (3 steps), writes vi_probe_doorwatch.json
  python vi_probe.py <PS5 IP> npcwatch     (with vi-patch-attack-1.elf) why the crosshair still shows the slashed circle on
                                           NPCs when aiming in the house area, writes vi_probe_npcwatch.json
  python vi_probe.py <PS5 IP> defpath      which check turns the crosshair into the no-fire circle at the house edge
                                           (4 short steps), writes vi_probe_defpath.json
  python vi_probe.py <PS5 IP> reticle      records the code that switches the crosshair to the no-fire circle at the
                                           house edge (2 short steps), writes vi_probe_reticle.json
  python vi_probe.py <PS5 IP> aimpath      which branches of the game's aim decision run when she aims outside and at
                                           the house edge (6 short steps), writes vi_probe_aimpath.json
  python vi_probe.py <PS5 IP> framewatch2  the framewatch candidates one at a time, writes vi_probe_framewatch2.json
  python vi_probe.py <PS5 IP> framewatch   finds 'disabled this frame' marks on your character at the house edge
                                           and who sets them, writes vi_probe_framewatch.json
  python vi_probe.py <PS5 IP> aimcam       who writes the aim zoom when she aims outside, and at the house edge,
                                           writes vi_probe_aimcam.json
  python vi_probe.py <PS5 IP> aimflag      who sets the aim block flag at the house edge, then clears it while you
                                           try to aim, writes vi_probe_aimflag.json
  python vi_probe.py <PS5 IP> aiminput     finds where the game keeps the L2 (aim) state and reads it outside and
                                           at the house edge, writes vi_probe_aiminput.json
  python vi_probe.py <PS5 IP> aimforce     holds values that differ at the house edge at their outside state
                                           while you hold L2; you answer y/n; writes vi_probe_aimforce.json
  python vi_probe.py <PS5 IP> aimdiff      finds what changes on your character when she aims outside but not at
                                           the house edge, then who writes it, writes vi_probe_aimdiff.json
  python vi_probe.py <PS5 IP> aimsample    samples what the game runs while she aims outside and at the house
                                           edge (the gun must be drawable: vi-patch-rulecheck-3.elf), writes
                                           vi_probe_aimsample.json
  python vi_probe.py <PS5 IP> firewatch    (with vi-patch-firewatch-1.elf loaded) records the engine code that
                                           queues a shot, outside vs at the house edge, writes vi_probe_firewatch.json
  python vi_probe.py <PS5 IP> slotwatch    (with vi-patch-calltrace-7.elf or newer loaded) records the engine code that
                                           posts the weapon-pick event, writes vi_probe_slotwatch.json
  python vi_probe.py <PS5 IP> sforce       in the house, holds the sglob candidates at their outside values one test
                                           at a time (writes game memory), writes vi_probe_sforce.json
  python vi_probe.py <PS5 IP> exec A..     stop on up to 8 addresses Claude gives you (4 per round) (hex; w:ADDR = when the game
                                           writes that data) and record who did it, writes vi_probe_exec.json

What it does: it attaches to the game as a debugger, pauses it about 3-6 times a second for a moment and writes
down which game functions every game thread is inside (return addresses on the stack). Nothing in the game or
in your save is changed. While it samples, the game stutters; that is normal. It detaches when it ends (also on
Ctrl+C or an error).

Port 755: ps5debug-NG connects back to your PC on TCP port 755. On Windows allow Python through the firewall if
it asks. On Linux / macOS run it with sudo (ports below 1024).
"""
import json, os, re, socket, struct, sys, threading, time

MAGIC = 0xFFAABBCC
OK = 0x80000000                       # CMD_SUCCESS as sent on the wire
EXEC_SECONDS = 30                     # how long each exec-mode step records
EBOOT_SPAN = 0xF60E100                # size of the eboot image (01.002.001)
TEXT_END = 0x8F692DC                  # end of the eboot code segment

CMD_PROC_LIST, CMD_PROC_READ, CMD_PROC_MAPS, CMD_PROC_INFO = 0xBDAA0001, 0xBDAA0002, 0xBDAA0004, 0xBDAA000A
CMD_PROC_READ_STACK = 0xBDAA0023
CMD_PROC_WRITE = 0xBDAA0003
CMD_DBG_ATTACH, CMD_DBG_DETACH, CMD_DBG_WATCH = 0xBDBB0001, 0xBDBB0002, 0xBDBB0004
CMD_DBG_THREADS, CMD_DBG_GETREGS, CMD_DBG_GO, CMD_DBG_THRINFO = 0xBDBB0005, 0xBDBB0008, 0xBDBB0010, 0xBDBB0011


class ProbeError(Exception):
    pass


class PS5:
    def __init__(self, ip):
        self.ip = ip
        self.s = socket.create_connection((ip, 744), timeout=15)
        self.s.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
        self.lock = threading.Lock()

    def _recv(self, n):
        b = bytearray()
        while len(b) < n:
            c = self.s.recv(n - len(b))
            if not c:
                raise ProbeError("ps5debug-NG closed the connection")
            b += c
        return bytes(b)

    def _u32(self):
        return struct.unpack("<I", self._recv(4))[0]

    def _status(self, what):
        st = self._u32()
        if st != OK:
            raise ProbeError("%s failed (status %08x)" % (what, st))

    def _send(self, cmd, body=b""):
        self.s.sendall(struct.pack("<III", MAGIC, cmd, len(body)) + body)

    def procs(self):
        with self.lock:
            self._send(CMD_PROC_LIST)
            self._status("process list")
            n = self._u32()
            out = []
            for _ in range(n):
                e = self._recv(36)
                out.append((e[:32].split(b"\0")[0].decode("latin1"), struct.unpack("<i", e[32:])[0]))
            return out

    def info(self, pid):
        with self.lock:
            self._send(CMD_PROC_INFO, struct.pack("<I", pid))
            self._status("process info")
            r = self._recv(188)
            return {"name": r[4:44].split(b"\0")[0].decode("latin1"),
                    "titleid": r[108:124].split(b"\0")[0].decode("latin1")}

    def maps(self, pid):
        with self.lock:
            self._send(CMD_PROC_MAPS, struct.pack("<I", pid))
            self._status("memory map")
            n = self._u32()
            out = []
            for _ in range(n):
                e = self._recv(58)
                name = e[:32].split(b"\0")[0].decode("latin1")
                start, end, off, prot = struct.unpack("<QQQH", e[32:])
                out.append((name, start, end, prot))
            return out

    def read(self, pid, addr, n):
        with self.lock:
            self._send(CMD_PROC_READ, struct.pack("<IQI", pid, addr, n))
            self._status("memory read")
            return self._recv(n)

    def write(self, pid, addr, data):
        with self.lock:
            self._send(CMD_PROC_WRITE, struct.pack("<IQI", pid, addr, len(data)))
            self._status("memory write")
            self.s.sendall(data)
            self._status("memory write")

    def attach(self, pid):
        with self.lock:
            self._send(CMD_DBG_ATTACH, struct.pack("<I", pid))
            st = self._u32()
            if st == 0xF0000004:
                raise ProbeError("another debugger is attached to the game (close other ps5debug tools)")
            if st != OK:
                raise ProbeError("debugger attach failed (status %08x)" % st)

    def detach(self):
        with self.lock:
            self._send(CMD_DBG_DETACH)
            self._u32()

    def go(self, action):              # 0 resume, 1 stop
        with self.lock:
            self._send(CMD_DBG_GO, struct.pack("<I", action))
            self._status("stop/resume")

    def threads(self):
        with self.lock:
            self._send(CMD_DBG_THREADS)
            self._status("thread list")
            n = self._u32()
            return list(struct.unpack("<%dI" % n, self._recv(4 * n)))

    def thread_name(self, lwpid):
        with self.lock:
            self._send(CMD_DBG_THRINFO, struct.pack("<I", lwpid))
            st = self._u32()
            if st != OK:
                return "?"
            r = self._recv(40)
            return r[8:40].split(b"\0")[0].decode("latin1")

    def regs(self, lwpid):
        with self.lock:
            self._send(CMD_DBG_GETREGS, struct.pack("<I", lwpid))
            st = self._u32()
            if st != OK:
                return None
            r = self._recv(176)
            return {"rip": struct.unpack_from("<Q", r, 0x88)[0], "rsp": struct.unpack_from("<Q", r, 0xA0)[0],
                    "rbp": struct.unpack_from("<Q", r, 0x50)[0]}

    def stack(self, pid, rbp, rsp, depth=40):
        with self.lock:
            self._send(CMD_PROC_READ_STACK, struct.pack("<IQQI", pid, rbp, rsp, depth))
            st = self._u32()
            if st != OK:
                return []
            blen = self._u32()
            b = self._recv(blen)
        rets = []
        if len(b) < 4:
            return rets
        n = struct.unpack_from("<I", b, 0)[0]
        p = 4
        for _ in range(n):
            if p + 44 > len(b):
                break
            _rbp, _rsp, _srbp, ret, _fl, llen, clen = struct.unpack_from("<QQQQIII", b, p)
            p += 44 + llen + clen
            rets.append(ret)
        return rets

    def watch(self, idx, enabled, length, kind, addr):
        with self.lock:
            self._send(CMD_DBG_WATCH, struct.pack("<IIIIQ", idx, enabled, length, kind, addr))
            self._status("set watchpoint %d" % idx)


class Interrupts:
    """ps5debug-NG connects to us on port 755 when we attach; breakpoint hits arrive there."""
    def __init__(self):
        self.srv = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        self.srv.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        try:
            self.srv.bind(("0.0.0.0", 755))
        except OSError as e:
            raise ProbeError("cannot listen on port 755 (%s). On Linux/macOS run with sudo; close other ps5debug "
                             "tools (they use the same port)." % e)
        self.srv.listen(1)
        self.conn = None
        self.events = []
        self.cv = threading.Condition()
        threading.Thread(target=self._run, daemon=True).start()

    def _run(self):
        try:
            self.conn, _ = self.srv.accept()
            buf = b""
            while True:
                c = self.conn.recv(65536)
                if not c:
                    return
                buf += c
                while len(buf) >= 0x4A0:
                    pkt, buf = buf[:0x4A0], buf[0x4A0:]
                    lwpid = struct.unpack_from("<I", pkt, 0)[0]
                    r = pkt[0x30:0x30 + 176]
                    ev = {"lwpid": lwpid, "rip": struct.unpack_from("<Q", r, 0x88)[0],
                          "rsp": struct.unpack_from("<Q", r, 0xA0)[0], "rbp": struct.unpack_from("<Q", r, 0x50)[0],
                          "regs": list(struct.unpack_from("<15Q", r, 0))}
                    with self.cv:
                        self.events.append(ev)
                        self.cv.notify_all()
        except OSError:
            return

    def wait(self, timeout):
        with self.cv:
            if not self.events and timeout > 0:
                self.cv.wait(timeout)
            ev, self.events = self.events, []
            return ev

    def close(self):
        for s in (self.conn, self.srv):
            try:
                if s:
                    s.close()
            except OSError:
                pass


def find_game(ps):
    for name, pid in ps.procs():
        if name.lower().startswith("eboot"):
            try:
                if ps.info(pid)["titleid"] == "PPSA38500":
                    return pid
            except ProbeError:
                pass
    for name, pid in ps.procs():
        try:
            if ps.info(pid)["titleid"] == "PPSA38500":
                return pid
        except ProbeError:
            pass
    raise ProbeError("GTA VI is not running (start the game and load your save first)")


VERSION_RVA = 0x9717D40                         # read-only data of 01.002.001 (code pages are execute-only)
VERSION_BYTES = "b0105900dc9c59fd6f00000000410e10"


def eboot_base(ps, pid):
    """find the base whose read-only data has the 01.002.001 bytes: every mapping start, then 0x400000"""
    maps = ps.maps(pid)
    cands = [s for (n, s, e, p) in maps if "eboot" in n.lower()]
    cands += [0x400000] + [s for (n, s, e, p) in maps]
    seen, tried = set(), []
    for b in cands:
        if b in seen:
            continue
        seen.add(b)
        try:
            got = ps.read(pid, b + VERSION_RVA, 16).hex()
        except ProbeError:
            got = "(unreadable)"
        if got == VERSION_BYTES:
            return b
        if len(tried) < 6:
            tried.append("0x%x -> %s" % (b, got))
    lines = ["%-32s %012x-%012x prot %x" % (n, s, e, p) for (n, s, e, p) in maps[:40]]
    raise ProbeError("could not confirm GTA VI 01.002.001 in memory.\n  tried: " + "\n         ".join(tried) +
                     "\n  first memory maps:\n    " + "\n    ".join(lines) +
                     "\n  (send this whole message to Claude)")


def rva(a, base):
    return a - base if base <= a < base + EBOOT_SPAN else None


class Sampler:
    def __init__(self, ps, pid, base):
        self.ps, self.pid, self.base = ps, pid, base
        self.names = {}
        self.useful = None                     # lwpids whose stacks reach game code

    def sample(self):
        """stop the game, read every (useful) thread's stack, resume. Returns {thread: [rvas]}."""
        ps = self.ps
        ps.go(1)
        out = {}
        try:
            lw = ps.threads()
            todo = lw if self.useful is None else [t for t in lw if t in self.useful]
            for t in todo:
                if t not in self.names:
                    self.names[t] = ps.thread_name(t)
                r = ps.regs(t)
                if not r:
                    continue
                chain = [r["rip"]] + ps.stack(self.pid, r["rbp"], r["rsp"])
                rv = [x for x in (rva(a, self.base) for a in chain) if x is not None and x < TEXT_END]
                if rv:
                    out["%s/%d" % (self.names[t], t)] = rv
        finally:
            ps.go(0)
        return out

    def learn_threads(self, samples):
        seen = set()
        for s in samples:
            for k in s:
                seen.add(int(k.rsplit("/", 1)[1]))
        self.useful = seen


def ask(msg):
    print()
    print(msg)
    input("   ...press Enter on the PC when you are ready ")


def run_phase(sampler, label, seconds):
    print("   sampling '%s' for %d s - keep doing it until it says done" % (label, seconds))
    samples, t0 = [], time.time()
    while time.time() - t0 < seconds:
        try:
            samples.append(sampler.sample())
        except ProbeError as e:
            print("   (sample skipped: %s)" % e)
        sys.stdout.write("\r   %d samples" % len(samples))
        sys.stdout.flush()
    print("\r   done: %d samples          " % len(samples))
    return samples


def guided(ps, pid, base, ip):
    sampler = Sampler(ps, pid, base)
    print("\nFinding the game threads (a few seconds)...")
    first = [sampler.sample() for _ in range(3)]
    sampler.learn_threads(first)
    print("   %d threads run game code" % len(sampler.useful))
    steps = [
        ("outside_wheel_closed", "STEP 1/4: stand OUTSIDE the house area (where the gun works). Do not open the "
         "weapon wheel. Just stand still."),
        ("outside_wheel_open", "STEP 2/4: still OUTSIDE. Hold the weapon wheel OPEN and keep the stick on the "
         "PISTOL the whole time."),
        ("inside_wheel_open", "STEP 3/4: walk INTO the house area (gun blocked). Hold the weapon wheel OPEN and keep "
         "the stick on the PISTOL the whole time."),
        ("inside_wheel_closed", "STEP 4/4: still INSIDE. Close the wheel and just stand still."),
    ]
    report = {"tool": "vi_probe 3", "ps5": ip, "pid": pid, "base": base, "phases": {}}
    for key, text in steps:
        ask(text)
        report["phases"][key] = run_phase(sampler, key, 20)
    return report


def aim_sample(ps, pid, base, ip):
    """sampling profile: gun out idle / aiming outside / aiming at the house edge"""
    sampler = Sampler(ps, pid, base)
    print("\nFinding the game threads (a few seconds)...")
    first = [sampler.sample() for _ in range(3)]
    sampler.learn_threads(first)
    print("   %d threads run game code" % len(sampler.useful))
    steps = [
        ("outside_idle", "STEP 1/3: stand OUTSIDE with the pistol drawn. Do NOT aim. Just stand still.", 25),
        ("outside_aim", "STEP 2/3: still OUTSIDE. HOLD L2 (aim) the whole time. Do not fire.", 30),
        ("edge_aim", "STEP 3/3: walk to the HOUSE EDGE, draw the pistol, then HOLD L2 the whole time.", 30),
    ]
    report = {"tool": "vi_probe 29 aimsample", "ps5": ip, "pid": pid, "base": base, "phases": {}}
    for key, text, secs in steps:
        ask(text)
        report["phases"][key] = run_phase(sampler, key, secs)
    return report


def find_aimdiff(ps, pid, base, intr):
    """what changes on the player when she aims outside (and stays unchanged when L2 is held at the house edge);
    then who writes it"""
    report = {"tool": "vi_probe 29 aimdiff", "base": base}
    print("   collecting your character's objects (a few seconds)...")
    ped, objs = collect_objects(ps, pid, base, cap=3000, comps=True)
    order = sorted(objs, key=lambda o: (objs[o][3], o))
    print("\n   %d objects" % len(order))
    steps = [("idle", "STEP 1/3: stand OUTSIDE with the pistol drawn. Do NOT aim. Stand still until it says done."),
             ("aim", "STEP 2/3: still OUTSIDE. HOLD L2 (aim) the whole time until it says done. Do not fire."),
             ("edge", "STEP 3/3: go to the HOUSE EDGE, draw the pistol, HOLD L2 the whole time until it says done.")]
    acc = {}
    for key, text in steps:
        ask(text)
        acc[key] = zone_samples(ps, pid, objs, order, 4, key)
    cands = []
    for o in order:
        if o not in acc["idle"] or o not in acc["aim"] or o not in acc["edge"]:
            continue
        I, A, E = acc["idle"][o], acc["aim"][o], acc["edge"][o]
        n = min(len(I[0]), len(A[0]), len(E[0]))
        for i in range(n):
            if len(I[3][i]) == 1 and len(A[3][i]) == 1 and len(E[3][i]) == 1:
                vi, va, ve = I[0][i], A[0][i], E[0][i]
                if vi != va and ve == vi:
                    sz, parent, poff, depth = objs[o]
                    cands.append({"obj": o, "off": i * 4, "idle": vi, "aim": va, "edge": ve, "depth": depth,
                                  "parent": parent, "poff": poff})
    cands.sort(key=lambda c: (c["depth"], c["obj"], c["off"]))
    report["candidates"] = cands[:400]
    print("   %d words change when aiming outside but not at the edge" % len(cands))
    for c in cands[:20]:
        print("     obj %x +%x  idle %08x aim %08x  (depth %d)" % (c["obj"], c["off"], c["idle"], c["aim"], c["depth"]))
    pick = [c for c in cands if c["depth"] == 0][:4] or cands[:4]
    report["watched"] = pick
    if not pick:
        return report

    def arm(on):
        for i, c in enumerate(pick):
            ps.watch(i, 1 if on else 0, 3, 1, (c["obj"] + c["off"]) if on else 0)

    def release():
        for _ in intr.wait(0.3):
            try:
                ps.go(0)
            except ProbeError:
                pass
    hits, seen = [], {}
    wsteps = [("w_outside", 25, "STEP 4/5: go OUTSIDE with the pistol drawn. Press Enter, then press and release L2 "
                                "5 times (aim, let go, aim...)."),
              ("w_edge", 25, "STEP 5/5: go to the HOUSE EDGE with the pistol drawn. Press Enter, then press and release "
                             "L2 5 times.")]
    try:
        for label, secs, text in wsteps:
            ask(text)
            arm(True)
            t0, n0, total = time.time(), len(hits), 0
            while time.time() - t0 < secs and total < 1500:
                for ev in intr.wait(0.5):
                    total += 1
                    ent = {"phase": label, "rip": rva(ev["rip"], base), "t": round(time.time() - t0, 2)}
                    try:
                        ent["stack"] = [rva(a, base) for a in ps.stack(pid, ev["rbp"], ev["rsp"], 64)]
                    except ProbeError:
                        ent["stack"] = []
                    k = (label, ent["rip"], tuple(ent["stack"][:16]))
                    seen[k] = seen.get(k, 0) + 1
                    if seen[k] <= 4:
                        hits.append(ent)
                    try:
                        ps.go(0)
                    except ProbeError:
                        pass
                sys.stdout.write("\r   %d writes" % total)
                sys.stdout.flush()
            arm(False)
            release()
            print("\r   step done: %d hits          " % (len(hits) - n0))
    finally:
        try:
            arm(False)
        except ProbeError:
            pass
        release()
    report["hits"] = hits
    report["counts"] = [{"phase": k[0], "rip": k[1], "stack": list(k[2]), "n": v} for k, v in seen.items()]
    return report


def parse_targets(args):
    """'54e0d10' = stop when that code runs; 'w:adb71ac' = stop when the game writes that address (4 bytes)"""
    out = []
    for x in args:
        if x.lower().startswith("w:"):
            out.append(("write", int(x[2:], 16)))
        else:
            out.append(("exec", int(x, 16)))
    return out[:8]


def exec_group(ps, pid, base, targets, intr, gname, hits, seen):
    def arm(on):
        for i, (kind, r) in enumerate(targets):
            if not on:
                ps.watch(i, 0, 0, 0, 0)
            elif kind == "write":
                ps.watch(i, 1, 3, 1, base + r)    # 4 bytes, write
            else:
                ps.watch(i, 1, 0, 0, base + r)    # 1 byte, execute

    def release():                            # a hit that arrived after disarming: let the game run again
        for _ in intr.wait(0.3):
            try:
                ps.go(0)
            except ProbeError:
                pass

    for i, (kind, r) in enumerate(targets):
        print("   watch %d: %s at RVA %x" % (i, kind, r))
    steps = [("outside", "STEP 1/2: OUTSIDE the house area (gun works). When you press Enter, open the weapon wheel, "
              "move to the PISTOL and select it. Do it 2-3 times during the %d s." % EXEC_SECONDS),
             ("inside", "STEP 2/2: INSIDE the house area (gun blocked). When you press Enter, do the same: open the "
              "wheel, move to the PISTOL, try to select it, 2-3 times during the %d s." % EXEC_SECONDS)]
    try:
        for label, text in steps:
            label = gname + label
            ask(text)
            arm(True)
            t0, n0 = time.time(), len(hits)
            while time.time() - t0 < EXEC_SECONDS:
                for ev in intr.wait(0.5):
                    ent = {"phase": label, "rip": rva(ev["rip"], base), "t": round(time.time() - t0, 2),
                           "lwpid": ev["lwpid"], "regs": ev["regs"]}
                    try:
                        ent["stack"] = [rva(a, base) for a in ps.stack(pid, ev["rbp"], ev["rsp"])]
                    except ProbeError:
                        ent["stack"] = []
                    k = (label, ent["rip"], tuple(ent["stack"][:8]))
                    seen[k] = seen.get(k, 0) + 1
                    if seen[k] <= 20:                 # keep at most 20 identical hits per step
                        hits.append(ent)
                    try:
                        ps.go(0)
                    except ProbeError:
                        pass
                sys.stdout.write("\r   %d hits" % (len(hits) - n0))
                sys.stdout.flush()
            arm(False)
            release()
            print("\r   step done: %d hits          " % (len(hits) - n0))
    finally:
        try:
            arm(False)
        except ProbeError:
            pass
        release()


def exec_mode(ps, pid, base, targets, intr):
    hits, seen = [], {}
    groups = [targets[i:i + 4] for i in range(0, len(targets), 4)]
    for gi, grp in enumerate(groups):
        if len(groups) > 1:
            print("\n=== Round %d of %d ===" % (gi + 1, len(groups)))
        exec_group(ps, pid, base, grp, intr, "r%d_" % (gi + 1) if len(groups) > 1 else "", hits, seen)
    counts = [{"phase": k[0], "rip": k[1], "stack": list(k[2]), "n": v} for k, v in seen.items()]
    return {"tool": "vi_probe 3 exec", "base": base, "targets": targets, "hits": hits, "counts": counts}


UNARMED = 0xA2719263                          # joaat("weapon_unarmed"), used by the game's own code
PED_PTR = 0xDCDBCB0                           # the local player ped pointer (LeonidaMenu / VI-Patch)


def is_heap(v, base):
    return 0x100000000 <= v < 0x8000000000 and not (base <= v < base + 0x10000000) and v % 8 == 0


ECS_NTYPES = 0xDCECE4C      # u32: component types per entity
ECS_SLOTS = 0xDCECE58       # u16 table: slot of (entity, type)
ECS_POOLS = 0xDCECE68       # pool table: +type*0x10 = base, +8 = stride


def player_components(ps, pid, base, ped):
    """the player's ECS components (config flags, weapon state ... are kept here, not in the ped object)"""
    out = {}
    try:
        eid = struct.unpack("<I", ps.read(pid, ped + 0x9C, 4))[0]
        if eid & 0x3E0000 != 0x60000:
            print("   (player entity id %x not as expected, components skipped)" % eid)
            return out
        nt = struct.unpack("<I", ps.read(pid, base + ECS_NTYPES, 4))[0]
        slots = struct.unpack("<Q", ps.read(pid, base + ECS_SLOTS, 8))[0]
        pools = struct.unpack("<Q", ps.read(pid, base + ECS_POOLS, 8))[0]
        if not (0 < nt < 1024) or not slots or not pools:
            print("   (component tables not as expected, skipped)")
            return out
        row = ps.read(pid, slots + (eid & 0x1FFFF) * nt * 2, nt * 2)
        ptab = ps.read(pid, pools, nt * 0x10)
        for t in range(nt):
            sl = struct.unpack_from("<H", row, t * 2)[0]
            if sl == 0xFFFF:
                continue
            pb, stride = struct.unpack_from("<QQ", ptab, t * 0x10)
            if not pb or not (0 < stride <= 0x100000):
                continue
            out[t] = (pb + sl * stride, min(stride, 0x2000))
        print("   player entity %x: %d components" % (eid, len(out)))
    except ProbeError as e:
        print("   (components not readable: %s)" % e)
    return out


def collect_objects(ps, pid, base, cap=6000, comps=False):
    """the player ped and the objects it points to, three levels deep. objs[addr] = (size, parent, offset, depth)"""
    ped = struct.unpack("<Q", ps.read(pid, base + PED_PTR, 8))[0]
    if not is_heap(ped, base):
        raise ProbeError("no player character found (load your save, and keep Combat Ready Mandy=0 for this test)")
    objs = {ped: (0x4000, 0, 0, 0)}
    level = [ped]
    if comps:
        for t, (a, sz) in player_components(ps, pid, base, ped).items():
            if a not in objs:
                objs[a] = (sz, -1 - t, t, 0)            # parent < 0: component of type t
                level.append(a)
    for depth, size in ((1, 0x1000), (2, 0x800), (3, 0x400)):
        nxt = []
        for o in level:
            try:
                data = ps.read(pid, o, objs[o][0])
            except ProbeError:
                continue
            for i in range(0, len(data) - 7, 8):
                v = struct.unpack_from("<Q", data, i)[0]
                if is_heap(v, base) and v not in objs and len(objs) < cap:
                    objs[v] = (size, o, i, depth)
                    nxt.append(v)
        level = nxt
        sys.stdout.write("\r   level %d: %d objects" % (depth, len(objs)))
        sys.stdout.flush()
    print()
    return ped, objs


def read_objs(ps, pid, objs, which):
    out = {}
    for n, o in enumerate(which):
        try:
            out[o] = ps.read(pid, o, objs[o][0])
        except ProbeError:
            pass
        if n % 200 == 0:
            sys.stdout.write("\r   reading %d/%d" % (n, len(which)))
            sys.stdout.flush()
    sys.stdout.write("\r   read %d objects          \n" % len(which))
    return out


def words(data):
    return struct.unpack("<%dI" % (len(data) // 4), data[:len(data) // 4 * 4])


def score(a, b, objs, o, off):
    """how much a changed value looks like 'the weapon in hand': pointers and hashes first"""
    sz, parent, poff, depth = objs[o]
    s = 0
    if off % 8 == 0:
        pass
    fa = struct.unpack("<f", struct.pack("<I", a))[0]
    fb = struct.unpack("<f", struct.pack("<I", b))[0]
    floaty = all(abs(x) < 1e5 and (x == 0 or abs(x) > 1e-4) for x in (fa, fb))
    if UNARMED in (a, b):
        s += 100
    if a > 0xFFFF and b > 0xFFFF and not floaty:
        s += 10                                   # hash-like or pointer half
    if a < 64 and b < 64:
        s += 5                                    # slot / index
    if floaty and a > 0xFFFF:
        s -= 5                                    # floats are mostly animation noise
    return s - depth


def find_weapon(ps, pid, base, intr):
    report = {"tool": "vi_probe 5 weapon", "base": base}
    ask("STEP 1/5: stand OUTSIDE the house area (gun works) with FISTS (unarmed) in hand. Stand still until it "
        "says done (it can take a minute).")
    print("   finding your character in memory...")
    ped, objs = collect_objects(ps, pid, base)
    order = list(objs)
    A = read_objs(ps, pid, objs, order)
    nun = sum(1 for d in A.values() for w in words(d) if w == UNARMED)
    print("   %d places hold the 'unarmed' value" % nun)
    report.update({"ped": ped, "objects": len(objs), "unarmed_places": nun})
    ask("STEP 2/5: still outside, take out the PISTOL (hold it in your hand). Stand still until it says done.")
    B = read_objs(ps, pid, objs, order)
    cand = {}
    for o, da in A.items():
        db = B.get(o)
        if not db:
            continue
        wa, wb = words(da), words(db)
        for i in range(min(len(wa), len(wb))):
            if wa[i] != wb[i]:
                cand[(o, i * 4)] = (wa[i], wb[i])
    print("   %d values changed" % len(cand))
    B2 = read_objs(ps, pid, objs, sorted({o for o, _ in cand}))
    cand = {k: v for k, v in cand.items() if k[0] in B2 and words(B2[k[0]])[k[1] // 4] == v[1]}
    print("   %d of them are steady with the pistol" % len(cand))
    ask("STEP 3/5: put the pistol away again (FISTS in hand). Stand still until it says done.")
    keep = {}
    for rnd in range(2):
        C = read_objs(ps, pid, objs, sorted({o for o, _ in cand}))
        keep = {k: v for k, v in cand.items() if k[0] in C and words(C[k[0]])[k[1] // 4] == v[0]}
        cand = keep
        time.sleep(0.5)
    print("   %d values follow the weapon in your hand" % len(keep))
    ranked = sorted(keep.items(), key=lambda kv: -score(kv[1][0], kv[1][1], objs, kv[0][0], kv[0][1]))
    def path(o):
        p = []
        while o != ped and o in objs:
            sz, parent, poff, depth = objs[o]
            p.append(poff)
            o = parent
        return list(reversed(p))
    report["weapon_fields"] = [{"addr": o + off, "obj": o, "off": off, "path": path(o), "depth": objs[o][3],
                                "fists": a, "pistol": b, "score": score(a, b, objs, o, off)}
                               for (o, off), (a, b) in ranked[:400]]
    if not ranked:
        print("   none found: send the report anyway.")
        return report
    targets = [o + off for (o, off), _ in ranked[:4]]
    print("   watching the 4 most likely: " + ", ".join("%x" % t for t in targets))

    def arm(on):
        for i, a in enumerate(targets):
            ps.watch(i, 1 if on else 0, 3, 1, a if on else 0)

    def release():
        for _ in intr.wait(0.3):
            try:
                ps.go(0)
            except ProbeError:
                pass
    hits, seen = [], {}
    steps = [("outside", "STEP 4/5: OUTSIDE: open the weapon wheel, pick the PISTOL, then switch back to fists. "
              "Do it 2-3 times during the %d s." % EXEC_SECONDS),
             ("inside", "STEP 5/5: stand OUTSIDE right next to the house area with the PISTOL drawn. Press Enter "
              "and walk INTO the house area (she puts the gun away). Walk out, draw it, walk in again, within %d s."
              % EXEC_SECONDS)]
    try:
        for label, text in steps:
            ask(text)
            arm(True)
            t0, n0 = time.time(), len(hits)
            while time.time() - t0 < EXEC_SECONDS:
                for ev in intr.wait(0.5):
                    ent = {"phase": label, "rip": rva(ev["rip"], base), "t": round(time.time() - t0, 2),
                           "regs": ev["regs"]}
                    try:
                        ent["stack"] = [rva(a, base) for a in ps.stack(pid, ev["rbp"], ev["rsp"])]
                    except ProbeError:
                        ent["stack"] = []
                    k = (label, ent["rip"], tuple(ent["stack"][:10]))
                    seen[k] = seen.get(k, 0) + 1
                    if seen[k] <= 20:
                        hits.append(ent)
                    try:
                        ps.go(0)
                    except ProbeError:
                        pass
                sys.stdout.write("\r   %d hits" % (len(hits) - n0))
                sys.stdout.flush()
            arm(False)
            release()
            print("\r   step done: %d hits          " % (len(hits) - n0))
    finally:
        try:
            arm(False)
        except ProbeError:
            pass
        release()
    report["watched"] = targets
    report["hits"] = hits
    report["counts"] = [{"phase": k[0], "rip": k[1], "stack": list(k[2]), "n": v} for k, v in seen.items()]
    return report


def zone_samples(ps, pid, objs, order, rounds, label):
    """per word: (first value, OR of all samples, AND of all samples, number of distinct values up to 4)"""
    acc = {}
    for r in range(rounds):
        sys.stdout.write("   %s sample %d/%d\n" % (label, r + 1, rounds))
        D = read_objs(ps, pid, objs, order)
        for o, d in D.items():
            w = words(d)
            a = acc.get(o)
            if a is None:
                acc[o] = [list(w), list(w), list(w), [{x} for x in w]]
                continue
            n = min(len(w), len(a[0]))
            for i in range(n):
                x = w[i]
                a[1][i] |= x
                a[2][i] &= x
                if len(a[3][i]) < 4:
                    a[3][i].add(x)
        time.sleep(0.3)
    return acc


def find_zone(ps, pid, base, intr):
    """what is different on the player while standing in the no-weapon area, including flags that are
    set again every frame (those never look steady in a single snapshot)"""
    report = {"tool": "vi_probe 7 zone", "base": base}
    ask("STEP 1/5: stand OUTSIDE the house area (gun works), FISTS in hand, no menus open. Stand still until "
        "it says done (a few minutes).")
    print("   finding your character in memory...")
    ped, objs = collect_objects(ps, pid, base, cap=4000, comps=True)
    order = list(objs)
    report.update({"ped": ped, "objects": len(objs)})
    O1 = zone_samples(ps, pid, objs, order, 5, "outside")
    ask("STEP 2/5: walk INTO the house area (where the wheel is greyed). FISTS in hand, no menus open. "
        "Stand still until it says done.")
    I = zone_samples(ps, pid, objs, order, 6, "inside")
    ask("STEP 3/5: walk back OUTSIDE (gun works again). FISTS in hand. Stand still until it says done.")
    O2 = zone_samples(ps, pid, objs, order, 4, "outside again")
    cand = []
    for o in order:
        if o not in O1 or o not in I or o not in O2:
            continue
        a1, ai, a2 = O1[o], I[o], O2[o]
        n = min(len(a1[0]), len(ai[0]), len(a2[0]))
        for i in range(n):
            out_or, out_and = a1[1][i] | a2[1][i], a1[2][i] & a2[2][i]
            in_or, in_and = ai[1][i], ai[2][i]
            vo = a1[3][i] | a2[3][i]
            if len(vo) > 3:
                continue                                  # busy outside: timers, positions, animation
            new_bits = in_or & ~out_or                    # set (at least sometimes) inside, never outside
            lost_bits = out_and & ~in_and                 # always set outside, (sometimes) clear inside
            if not new_bits and not lost_bits:
                continue
            steady_in = len(ai[3][i]) == 1
            nb = bin(new_bits).count("1") + bin(lost_bits).count("1")
            s = 20 - min(nb, 16) - objs[o][3] * 2
            if objs[o][1] < 0:
                s += 8                                    # a component of the player (flags live there)
            if len(vo) == 1 and steady_in:
                s += 6                                    # one value outside, another one inside
            elif not steady_in:
                s += 3                                    # set again every frame inside
            if nb > 8:
                s -= 10
            cand.append((s, o, i * 4, new_bits, lost_bits, sorted(vo), sorted(ai[3][i])))
    cand.sort(key=lambda c: -c[0])
    print("   %d values differ in the house" % len(cand))

    def path(o):
        p = []
        while o != ped and o in objs:
            p.append(objs[o][2])
            if objs[o][1] < 0:
                p.append("c")
                break
            o = objs[o][1]
        return list(reversed(p))
    report["components"] = {str(-1 - v[1]): k for k, v in objs.items() if v[1] < 0}
    report["zone_fields"] = [{"addr": o + off, "obj": o, "off": off, "path": path(o), "depth": objs[o][3],
                              "new_bits": nb_, "lost_bits": lb, "outside": vo, "inside": vi, "score": s}
                             for s, o, off, nb_, lb, vo, vi in cand[:600]]
    if not cand:
        return report
    targets = [o + off for _, o, off, _, _, _, _ in cand[:4]]
    print("   watching who writes the 4 most likely: " + ", ".join("%x" % t for t in targets))

    def arm(on):
        for i, a in enumerate(targets):
            ps.watch(i, 1 if on else 0, 3, 1, a if on else 0)

    def release():
        for _ in intr.wait(0.3):
            try:
                ps.go(0)
            except ProbeError:
                pass
    hits, seen = [], {}
    steps = [("inside", "STEP 4/5: walk INTO the house area again, then open the weapon wheel 2-3 times during "
              "the %d s." % EXEC_SECONDS),
             ("outside", "STEP 5/5: walk back OUTSIDE and open the weapon wheel 2-3 times during the %d s."
              % EXEC_SECONDS)]
    try:
        for label, text in steps:
            ask(text)
            arm(True)
            t0, n0 = time.time(), len(hits)
            while time.time() - t0 < EXEC_SECONDS:
                for ev in intr.wait(0.5):
                    ent = {"phase": label, "rip": rva(ev["rip"], base), "t": round(time.time() - t0, 2),
                           "regs": ev["regs"]}
                    try:
                        ent["stack"] = [rva(a, base) for a in ps.stack(pid, ev["rbp"], ev["rsp"])]
                    except ProbeError:
                        ent["stack"] = []
                    k = (label, ent["rip"], tuple(ent["stack"][:10]))
                    seen[k] = seen.get(k, 0) + 1
                    if seen[k] <= 20:
                        hits.append(ent)
                    try:
                        ps.go(0)
                    except ProbeError:
                        pass
                sys.stdout.write("\r   %d hits" % (len(hits) - n0))
                sys.stdout.flush()
            arm(False)
            release()
            print("\r   step done: %d hits          " % (len(hits) - n0))
    finally:
        try:
            arm(False)
        except ProbeError:
            pass
        release()
    report["watched"] = targets
    report["hits"] = hits
    report["counts"] = [{"phase": k[0], "rip": k[1], "stack": list(k[2]), "n": v} for k, v in seen.items()]
    return report


RULE_TAB, RULE_CNT = 0xADB4790, 0xADB4798      # sorted rule sets: 32 B {u32 id, .., +0x10 rules ptr, +0x18 u16 count}
RULE_ARRAYS = [("level", 0x661), ("level2", 0x680), ("prio", 0x69F), ("x", 0x6BE), ("active", 0x6DD),
               ("applied level", 0x6FC), ("applied level2", 0x71B), ("applied prio", 0x73A), ("applied x", 0x759),
               ("applied active", 0x778)]


def rule_state(ps, pid, comp):
    d = ps.read(pid, comp + 0x661, 0x778 + 31 - 0x661)
    return {name: list(d[off - 0x661: off - 0x661 + 31]) for name, off in RULE_ARRAYS}


def find_rules(ps, pid, base, intr):
    """the player's area rules (31 kinds) outside / inside, the game's rule sets, and who reads the rule that the
    house area turns on while you open the weapon wheel"""
    report = {"tool": "vi_probe 8 rules", "base": base}
    ped = struct.unpack("<Q", ps.read(pid, base + PED_PTR, 8))[0]
    comps = player_components(ps, pid, base, ped)
    if 6 not in comps:
        raise ProbeError("the player's rule component (type 6) was not found")
    comp = comps[6][0]
    report.update({"ped": ped, "comp6": comp})
    try:
        n = struct.unpack("<H", ps.read(pid, base + RULE_CNT, 2))[0]
        tab = struct.unpack("<Q", ps.read(pid, base + RULE_TAB, 8))[0]
        sets = []
        if 0 < n < 20000 and tab:
            raw = ps.read(pid, tab, n * 32)
            for i in range(n):
                rid = struct.unpack_from("<I", raw, i * 32)[0]
                rp, rn = struct.unpack_from("<QH", raw, i * 32 + 0x10)
                rules = []
                if rp and 0 < rn < 64:
                    rr = ps.read(pid, rp, rn * 8)
                    rules = [list(rr[j * 8 + 4: j * 8 + 7]) for j in range(rn)]
                sets.append({"id": rid, "rules": rules})
        report["rule_sets"] = sets
        print("   %d rule sets in the game" % len(sets))
    except ProbeError as e:
        print("   (rule sets not readable: %s)" % e)
    states = {}
    for label, text in (("outside", "STEP 1/4: stand OUTSIDE the house area, no menus open."),
                        ("inside", "STEP 2/4: walk INTO the house area (wheel greyed), no menus open.")):
        ask(text)
        states[label] = [rule_state(ps, pid, comp) for _ in range(4) if not time.sleep(0.4)]
    report["states"] = states
    diff = sorted({k for name, _ in RULE_ARRAYS for st_o in states["outside"] for st_i in states["inside"]
                   for k in range(31) if st_o[name][k] != st_i[name][k]})
    print("   rule kinds that differ in the house: %s" % (diff or "none"))
    report["differ"] = diff
    kind = 3 if (3 in diff or not diff) else diff[0]
    targets = [comp + 0x661 + kind, comp + 0x6DD + kind, comp + 0x6FC + kind, comp + 0x778 + kind]
    report["watched_kind"] = kind
    report["watched"] = targets
    print("   watching who READS rule kind %d" % kind)

    def arm(on):
        for i, a in enumerate(targets):
            ps.watch(i, 1 if on else 0, 0, 3, a if on else 0)

    def release():
        for _ in intr.wait(0.3):
            try:
                ps.go(0)
            except ProbeError:
                pass
    hits, seen = [], {}
    steps = [("inside", "STEP 3/4: stay INSIDE the house area. Open the weapon wheel and try to pick the PISTOL, "
              "2-3 times during the %d s." % EXEC_SECONDS),
             ("outside", "STEP 4/4: walk OUTSIDE. Open the weapon wheel and pick the PISTOL, then fists again, "
              "2-3 times during the %d s." % EXEC_SECONDS)]
    try:
        for label, text in steps:
            ask(text)
            arm(True)
            t0, n0 = time.time(), len(hits)
            while time.time() - t0 < EXEC_SECONDS:
                for ev in intr.wait(0.5):
                    ent = {"phase": label, "rip": rva(ev["rip"], base), "t": round(time.time() - t0, 2),
                           "regs": ev["regs"]}
                    try:
                        ent["stack"] = [rva(a, base) for a in ps.stack(pid, ev["rbp"], ev["rsp"])]
                    except ProbeError:
                        ent["stack"] = []
                    k = (label, ent["rip"], tuple(ent["stack"][:10]))
                    seen[k] = seen.get(k, 0) + 1
                    if seen[k] <= 5:
                        hits.append(ent)
                    try:
                        ps.go(0)
                    except ProbeError:
                        pass
                sys.stdout.write("\r   %d hits" % (len(hits) - n0))
                sys.stdout.flush()
            arm(False)
            release()
            print("\r   step done: %d hits          " % (len(hits) - n0))
    finally:
        try:
            arm(False)
        except ProbeError:
            pass
        release()
    report["hits"] = hits
    report["counts"] = [{"phase": k[0], "rip": k[1], "stack": list(k[2]), "n": v} for k, v in seen.items()]
    return report


FORCE_FILE = "vi_probe_force_progress.json"


def floaty(v):
    e = (v >> 23) & 0xFF
    return 0x60 <= e <= 0x9F


def zone_candidates(ps, pid, base, p1=None, p2=None):
    """steady differences outside / inside on the player's components and ped object: list of
    {t, off, out, inn} (t = component type, -1 = ped object)"""
    ped = struct.unpack("<Q", ps.read(pid, base + PED_PTR, 8))[0]
    if not is_heap(ped, base):
        raise ProbeError("no player character found (load your save, Combat Ready Mandy=0)")
    comps = player_components(ps, pid, base, ped)
    objs = {ped: (0x4000, -999, -1, 0)}
    for t, (a, sz) in comps.items():
        objs[a] = (sz, -1 - t, t, 0)
    order = list(objs)
    ask(p1 or "STEP 1: stand OUTSIDE the house area, FISTS in hand, no menus open. Stand still until it says done.")
    O = zone_samples(ps, pid, objs, order, 4, "outside")
    ask(p2 or "STEP 2: walk INTO the house area (wheel greyed). Stand still until it says done.")
    I = zone_samples(ps, pid, objs, order, 4, "inside")
    cands = []
    for o in order:
        if o not in O or o not in I:
            continue
        t = objs[o][2]
        a, b = O[o], I[o]
        n = min(len(a[0]), len(b[0]))
        ptrhalf = set()
        for i in range(0, n - 1, 2):                 # 64-bit pointers: leave both halves alone
            for arr in (a[0], b[0]):
                if 0x10 <= arr[i + 1] <= 0x7F and arr[i] and arr[i] % 8 == 0:
                    ptrhalf.update((i, i + 1))
        for i in range(n):
            if i in ptrhalf or len(a[3][i]) != 1 or len(b[3][i]) != 1:
                continue
            vo, vi = a[0][i], b[0][i]
            if vo == vi:
                continue
            nb = bin(vo ^ vi).count("1")
            if nb > 4 or (floaty(vo) and floaty(vi) and nb > 1):
                continue
            cands.append({"t": t, "off": i * 4, "out": vo, "inn": vi})
    return ped, comps, cands


class Holder:
    """keeps the given words at their outside bits (only the bits that differ) while the test runs"""
    def __init__(self, ps, pid, items):
        self.ps, self.pid, self.items = ps, pid, items
        self.stop = threading.Event()
        self.err = None
        self.th = threading.Thread(target=self._run, daemon=True)
        self.th.start()

    def _run(self):
        while not self.stop.is_set():
            try:
                for addr, out, inn in self.items:
                    d = out ^ inn
                    cur = struct.unpack("<I", self.ps.read(self.pid, addr, 4))[0]
                    want = (cur & ~d & 0xFFFFFFFF) | (out & d)
                    if want != cur:
                        self.ps.write(self.pid, addr, struct.pack("<I", want))
            except Exception as e:
                self.err = str(e)
                return
            time.sleep(0.02)

    def end(self):
        self.stop.set()
        self.th.join(2)


def yesno(msg):
    while True:
        r = input("\n" + msg + " [y/n] ").strip().lower()
        if r[:1] in ("y", "n"):
            return r[:1] == "y"


def force_mode(ps, pid, base):
    """put single values back to how they are outside while you stand in the house, and you say whether the gun
    can be picked. Groups first, then halves of the group that worked."""
    prog = None
    if os.path.exists(FORCE_FILE):
        try:
            prog = json.load(open(FORCE_FILE))
        except ValueError:
            prog = None
    if prog and prog.get("cands") and yesno("A force test was started before (%d groups done). Continue it?"
                                            % len(prog.get("done", []))):
        ped = struct.unpack("<Q", ps.read(pid, base + PED_PTR, 8))[0]
        comps = player_components(ps, pid, base, ped)
        if prog.get("running") is not None:
            g = prog["running"]
            print("   group %s was running when it stopped last time: marked as crash, skipped" % g)
            prog["done"].append({"group": g, "result": "crash"})
            prog["running"] = None
    else:
        ped, comps, cands = zone_candidates(ps, pid, base)
        groups = {}
        for c in cands:
            groups.setdefault(c["t"], []).append(c)
        glist = []
        for t in sorted(groups):
            g = groups[t]
            for k in range(0, len(g), 24):
                glist.append(g[k:k + 24])
        prog = {"cands": glist, "done": [], "running": None, "found": None}
        print("   %d values in %d groups" % (len(cands), len(glist)))
    json.dump(prog, open(FORCE_FILE, "w"))

    def addr_of(c):
        if c["t"] == -1:
            return ped + c["off"]
        return comps[c["t"]][0] + c["off"] if c["t"] in comps else None

    def trial(items, label):
        live = [(addr_of(c), c["out"], c["inn"]) for c in items if addr_of(c)]
        if not live:
            return False
        h = Holder(ps, pid, live)
        time.sleep(0.5)
        try:
            ok = yesno("%s is ON (%d values held at their outside state). Open the weapon wheel: "
                       "can you pick the PISTOL now?" % (label, len(live)))
        finally:
            h.end()
        if h.err:
            print("   (writes stopped: %s)" % h.err)
        return ok

    ask("Go INTO the house area (wheel greyed) and stay there for the whole test. Each test holds a few values "
        "the way they are outside; you open the weapon wheel and answer y or n. If the game crashes, start the "
        "game again, go back into the house and run this again: it goes on after the group that crashed.")
    done_groups = {d["group"] for d in prog["done"]}
    for gi, g in enumerate(prog["cands"]):
        if gi in done_groups:
            continue
        prog["running"] = gi
        json.dump(prog, open(FORCE_FILE, "w"))
        t = g[0]["t"]
        ok = trial(g, "Test %d/%d (%s)" % (gi + 1, len(prog["cands"]), "ped" if t == -1 else "component %d" % t))
        prog["running"] = None
        prog["done"].append({"group": gi, "result": "yes" if ok else "no"})
        json.dump(prog, open(FORCE_FILE, "w"))
        if ok:
            cur = g
            while len(cur) > 1:
                half = cur[:len(cur) // 2]
                if trial(half, "Narrowing (%d left)" % len(cur)):
                    cur = half
                elif trial(cur[len(cur) // 2:], "Narrowing, other half (%d left)" % len(cur)):
                    cur = cur[len(cur) // 2:]
                else:
                    print("   only works when both halves are on together: keeping %d values" % len(cur))
                    break
            prog["found"] = cur
            json.dump(prog, open(FORCE_FILE, "w"))
            print("\n   FOUND: %s" % ", ".join("%s+0x%x out %08x in %08x" % ("ped" if c["t"] == -1 else "c%d" % c["t"],
                                                                         c["off"], c["out"], c["inn"]) for c in cur))
            break
    else:
        print("\n   none of the groups made the gun work.")
    report = {"tool": "vi_probe 9 force", "base": base}
    report.update(prog)
    return report


AIMFORCE_FILE = "vi_probe_aimforce_progress.json"


def aimforce_mode(ps, pid, base):
    """like force, for aiming: values that differ between outside and the house edge (pistol drawn in both) are
    held at their outside state while you hold L2 at the edge; you say whether she aims"""
    prog = None
    if os.path.exists(AIMFORCE_FILE):
        try:
            prog = json.load(open(AIMFORCE_FILE))
        except ValueError:
            prog = None
    if prog and prog.get("cands") and yesno("An aim test was started before (%d groups done). Continue it?"
                                            % len(prog.get("done", []))):
        ped = struct.unpack("<Q", ps.read(pid, base + PED_PTR, 8))[0]
        comps = player_components(ps, pid, base, ped)
        if prog.get("running") is not None:
            g = prog["running"]
            print("   group %s was running when it stopped last time: marked as crash, skipped" % g)
            prog["done"].append({"group": g, "result": "crash"})
            prog["running"] = None
        prog["all_tried"] = True                  # a continued test never repeats "all values together"
        crashed = [d["group"] for d in prog["done"] if d["result"] == "crash"]
        if len(prog["done"]) >= len(prog["cands"]) and crashed and yesno(
                "All groups were tried; %d of them crashed. Test the values of those groups ONE AT A TIME now?"
                % len(crashed)):
            for g in crashed:
                for c in prog["cands"][g]:
                    prog["cands"].append([c])
    else:
        ped, comps, cands = zone_candidates(
            ps, pid, base,
            "STEP 1: stand OUTSIDE the house area with the PISTOL DRAWN (not aiming), no menus open. Stand still "
            "until it says done.",
            "STEP 2: go to the HOUSE EDGE (where she can draw but not aim), draw the PISTOL (not aiming). Stand still "
            "until it says done.")
        groups = {}
        for c in cands:
            groups.setdefault(c["t"], []).append(c)
        glist = []
        for t in sorted(groups):
            g = groups[t]
            for k in range(0, len(g), 24):
                glist.append(g[k:k + 24])
        prog = {"cands": glist, "done": [], "running": None, "found": None}
        print("   %d values in %d groups" % (len(cands), len(glist)))
    json.dump(prog, open(AIMFORCE_FILE, "w"))

    def addr_of(c):
        if c["t"] == -1:
            return ped + c["off"]
        return comps[c["t"]][0] + c["off"] if c["t"] in comps else None

    def trial(items, label):
        live = [(addr_of(c), c["out"], c["inn"]) for c in items if addr_of(c)]
        if not live:
            return False
        h = Holder(ps, pid, live)
        time.sleep(0.5)
        try:
            ok = yesno("%s is ON (%d values held at their outside state). Hold L2: does she RAISE THE GUN and aim?"
                       % (label, len(live)))
        finally:
            h.end()
        if h.err:
            print("   (writes stopped: %s)" % h.err)
        return ok

    ask("Stay at the HOUSE EDGE with the pistol drawn for the whole test. Each test holds some values the way they "
        "are outside; you hold L2 and answer y or n. If the game crashes, start it again, draw the pistol at the edge "
        "and run this again: it goes on after the group that crashed.")
    if not prog.get("all_tried"):
        prog["all_tried"] = True                  # saved first: if holding everything crashes, a rerun skips it
        json.dump(prog, open(AIMFORCE_FILE, "w"))
        if trial([c for g in prog["cands"] for c in g], "First test: ALL values together") is False:
            print("\n   holding all of them together does not let her aim.")
    done_groups = {d["group"] for d in prog["done"]}
    for gi, g in enumerate(prog["cands"]):
        if gi in done_groups:
            continue
        prog["running"] = gi
        json.dump(prog, open(AIMFORCE_FILE, "w"))
        t = g[0]["t"]
        ok = trial(g, "Test %d/%d (%s)" % (gi + 1, len(prog["cands"]), "ped" if t == -1 else "component %d" % t))
        prog["running"] = None
        prog["done"].append({"group": gi, "result": "yes" if ok else "no"})
        json.dump(prog, open(AIMFORCE_FILE, "w"))
        if ok:
            cur = g
            while len(cur) > 1:
                half = cur[:len(cur) // 2]
                if trial(half, "Narrowing (%d left)" % len(cur)):
                    cur = half
                elif trial(cur[len(cur) // 2:], "Narrowing, other half (%d left)" % len(cur)):
                    cur = cur[len(cur) // 2:]
                else:
                    print("   only works when both halves are on together: keeping %d values" % len(cur))
                    break
            prog["found"] = cur
            json.dump(prog, open(AIMFORCE_FILE, "w"))
            print("\n   FOUND: %s" % ", ".join("%s+0x%x out %08x in %08x" % ("ped" if c["t"] == -1 else "c%d" % c["t"],
                                                                           c["off"], c["out"], c["inn"]) for c in cur))
            break
    else:
        print("\n   none of the groups alone made her aim.")
    report = {"tool": "vi_probe 29 aimforce", "base": base}
    report.update(prog)
    return report


GZ_START, GZ_END, GZ_CHUNK = 0xA3F0000, 0xE7C8000, 0x100000


def gz_chunk(ps, pid, base, off, n, reps):
    o_r, a_d = 0, None
    for _ in range(reps):
        v = int.from_bytes(ps.read(pid, base + off, n), "little")
        o_r |= v
        a_d = v if a_d is None else (a_d & v)
    return o_r, a_d



def find_aiminput(ps, pid, base):
    """where the game keeps the aim button (L2) state in its own global data, and how that spot looks at the
    house edge (a disabled-control flag next to it would show up there)"""
    report = {"tool": "vi_probe 29 aiminput", "base": base}
    spans = [(o, min(GZ_CHUNK, GZ_END - o)) for o in range(GZ_START, GZ_END, GZ_CHUNK)]

    def full(label):
        res = {}
        t0 = time.time()
        for k, (o, n) in enumerate(spans):
            try:
                o_r, a_d = gz_chunk(ps, pid, base, o, n, 2)
                res[o] = (o_r, a_d, n)
            except ProbeError:
                pass
            sys.stdout.write("\r   %s %d/%d MB (%d s)" % (label, k + 1, len(spans), time.time() - t0))
            sys.stdout.flush()
        print()
        return res
    ask("STEP 1/4: stand OUTSIDE with the pistol drawn, do NOT touch L2. Stand still until it says done (a few minutes).")
    A = full("released")
    ask("STEP 2/4: still OUTSIDE: HOLD L2 (aim) the whole time until it says done (a few minutes).")
    B = full("held")
    cands = []
    for o in A:
        if o not in B:
            continue
        ao, aa, n = A[o]
        bo, ba, _ = B[o]
        steady = ~(ao ^ aa) & ~(bo ^ ba) & ((1 << (n * 8)) - 1)
        diff = (aa ^ ba) & steady
        if not diff:
            continue
        db = diff.to_bytes(n, "little")
        ab, bb = aa.to_bytes(n, "little"), ba.to_bytes(n, "little")
        pos = 0
        while True:
            pos = _next_nz(db, pos)
            if pos is None:
                break
            w = pos & ~3
            cands.append({"rva": o + w, "rel": struct.unpack_from("<I", ab, w)[0], "held": struct.unpack_from("<I", bb, w)[0]})
            pos = w + 4
            if len(cands) >= 4000:
                break
    del A, B
    print("   %d words follow L2 outside" % len(cands))
    report["n_cands"] = len(cands)

    def nb(label, reps=2):
        out = {}
        for c in cands:
            r = c["rva"] & ~0x3F
            if r in out:
                continue
            if len(out) >= 1500:
                break
            vals = []
            for _ in range(reps):
                try:
                    vals.append(ps.read(pid, base + r - 0x40, 0x100).hex())
                except ProbeError:
                    vals.append("")
            out[r] = vals
        print("   %s: read %d spots" % (label, len(out)))
        return out
    ask("STEP 3/4: still OUTSIDE: HOLD L2 again until it says done (short).")
    report["out_held"] = nb("outside held")
    ask("STEP 3b: still OUTSIDE, let go of L2 (pistol still drawn) until it says done (short).")
    report["out_rel"] = nb("outside released")
    ask("STEP 4/4: go to the HOUSE EDGE, draw the pistol, do NOT touch L2 until it says done (short).")
    report["edge_rel"] = nb("edge released")
    ask("STEP 4b: at the HOUSE EDGE, HOLD L2 until it says done (short).")
    report["edge_held"] = nb("edge held")
    report["cands"] = cands
    return report



def find_aimflag(ps, pid, base, intr):
    """the aim block flag candidate at 0xAF912A3 (set at the house edge): who writes it, and does clearing it let
    her aim"""
    report = {"tool": "vi_probe 29 aimflag", "base": base}
    A = base + 0xAF912A0
    report["value_now"] = struct.unpack("<I", ps.read(pid, A, 4))[0]
    print("   value now: %08x" % report["value_now"])
    hits, seen = [], {}

    def release():
        for _ in intr.wait(0.3):
            try:
                ps.go(0)
            except ProbeError:
                pass
    steps = [("edge", 20, "STEP 1/3: stand at the HOUSE EDGE with the pistol drawn. Press Enter, then hold L2 a few "
                          "times (press, let go, press...)."),
             ("walk", 25, "STEP 2/3: press Enter, then walk OUTSIDE and back to the HOUSE EDGE, pistol drawn.")]
    try:
        for label, secs, text in steps:
            ask(text)
            ps.watch(0, 1, 3, 1, A)
            t0, total = time.time(), 0
            while time.time() - t0 < secs and total < 1500:
                for ev in intr.wait(0.5):
                    total += 1
                    ent = {"phase": label, "rip": rva(ev["rip"], base), "t": round(time.time() - t0, 2)}
                    try:
                        ent["stack"] = [rva(a, base) for a in ps.stack(pid, ev["rbp"], ev["rsp"], 64)]
                    except ProbeError:
                        ent["stack"] = []
                    try:
                        ent["val"] = struct.unpack("<I", ps.read(pid, A, 4))[0]
                    except ProbeError:
                        pass
                    k = (label, ent["rip"], tuple(ent["stack"][:16]))
                    seen[k] = seen.get(k, 0) + 1
                    if seen[k] <= 4:
                        hits.append(ent)
                    try:
                        ps.go(0)
                    except ProbeError:
                        pass
                sys.stdout.write("\r   %d writes" % total)
                sys.stdout.flush()
            ps.watch(0, 0, 3, 1, 0)
            release()
            print()
    finally:
        try:
            ps.watch(0, 0, 3, 1, 0)
        except ProbeError:
            pass
        release()
    report["hits"] = hits
    report["counts"] = [{"phase": k[0], "rip": k[1], "stack": list(k[2]), "n": v} for k, v in seen.items()]
    ask("STEP 3/3: stay at the HOUSE EDGE with the pistol drawn. Press Enter: the flag is then kept cleared.")
    h = Holder(ps, pid, [(A, 0x00000000, 0x01000000)])
    time.sleep(0.5)
    try:
        report["aims_when_cleared"] = yesno("The flag is kept cleared now. Hold L2: does she RAISE THE GUN and aim?")
        if report["aims_when_cleared"]:
            report["fires_when_cleared"] = yesno("Press R2 while aiming: does she FIRE?")
    finally:
        h.end()
    report["holder_error"] = h.err
    return report



def find_aimcam(ps, pid, base, intr):
    """who writes the aim zoom (0xAF91284, 66 -> 100 when aiming) and the aiming bit (0xAF912A1) outside, and whether
    anything touches them at the house edge"""
    report = {"tool": "vi_probe 29 aimcam", "base": base}
    T = [base + 0xAF91284, base + 0xAF912A0, base + 0xAF91274]
    hits, seen = [], {}

    def arm(on):
        for i, a in enumerate(T):
            ps.watch(i, 1 if on else 0, 3, 1, a if on else 0)

    def release():
        for _ in intr.wait(0.3):
            try:
                ps.go(0)
            except ProbeError:
                pass
    steps = [("outside", 25, "STEP 1/2: stand OUTSIDE with the pistol drawn. Press Enter, then aim with L2 and let go, "
                             "5 times (about one per second)."),
             ("edge", 25, "STEP 2/2: go to the HOUSE EDGE, draw the pistol. Press Enter, then hold L2 and let go, 5 times.")]
    try:
        for label, secs, text in steps:
            ask(text)
            arm(True)
            t0, total = time.time(), 0
            while time.time() - t0 < secs and total < 2000:
                for ev in intr.wait(0.5):
                    total += 1
                    ent = {"phase": label, "rip": rva(ev["rip"], base), "t": round(time.time() - t0, 2)}
                    try:
                        ent["stack"] = [rva(a, base) for a in ps.stack(pid, ev["rbp"], ev["rsp"], 64)]
                    except ProbeError:
                        ent["stack"] = []
                    k = (label, ent["rip"], tuple(ent["stack"][:16]))
                    seen[k] = seen.get(k, 0) + 1
                    if seen[k] <= 3:
                        hits.append(ent)
                    try:
                        ps.go(0)
                    except ProbeError:
                        pass
                sys.stdout.write("\r   %d writes" % total)
                sys.stdout.flush()
            arm(False)
            release()
            print()
    finally:
        try:
            arm(False)
        except ProbeError:
            pass
        release()
    report["hits"] = hits
    report["counts"] = [{"phase": k[0], "rip": k[1], "stack": list(k[2]), "n": v} for k, v in seen.items()]
    return report



def find_framewatch(ps, pid, base, intr):
    """per-frame 'disabled' marks: words on the player that keep up with the game clock (set again every frame) at the
    house edge but not outside; then who writes them"""
    report = {"tool": "vi_probe 29 framewatch", "base": base}
    CLK = [("time", base + 0xE799610, 600), ("frame", base + 0xE76AC84, 4)]
    print("   collecting your character's objects...")
    ped, objs = collect_objects(ps, pid, base, cap=2500, comps=True)
    order = sorted(objs, key=lambda o: (objs[o][3], o))
    print("   %d objects" % len(order))

    def tracking(label, rounds=3):
        hit = None
        for r in range(rounds):
            clocks = [struct.unpack("<I", ps.read(pid, a, 4))[0] for _, a, _ in CLK]
            D = read_objs(ps, pid, objs, order)
            clocks2 = [struct.unpack("<I", ps.read(pid, a, 4))[0] for _, a, _ in CLK]
            cur = set()
            for o, d in D.items():
                w = words(d)
                for i, x in enumerate(w):
                    for k, (name, _, tol) in enumerate(CLK):
                        lo, hi = min(clocks[k], clocks2[k]) - tol, max(clocks[k], clocks2[k]) + tol
                        if lo <= x <= hi and x > tol * 4:
                            cur.add((o, i * 4, k))
            hit = cur if hit is None else (hit & cur)
            print("   %s round %d: %d words follow the clock" % (label, r + 1, len(hit)))
            time.sleep(0.7)
        return hit
    ask("STEP 1/4: stand at the HOUSE EDGE with the pistol drawn, HOLD L2 the whole time until it says done.")
    E = tracking("edge")
    ask("STEP 2/4: go OUTSIDE with the pistol drawn, HOLD L2 (aim) the whole time until it says done.")
    O = tracking("outside")
    only = sorted(E - O, key=lambda t: (objs[t[0]][3], t[0], t[1]))
    cands = [{"obj": o, "off": off, "clock": CLK[k][0], "depth": objs[o][3], "parent": objs[o][1], "poff": objs[o][2]}
             for o, off, k in only]
    report["candidates"] = cands
    print("   %d words keep up with the clock only at the edge" % len(cands))
    for c in cands[:20]:
        print("     obj %x +%x (%s, depth %d)" % (c["obj"], c["off"], c["clock"], c["depth"]))
    pick = cands[:4]
    report["watched"] = pick
    if not pick:
        return report

    def arm(on):
        for i, c in enumerate(pick):
            ps.watch(i, 1 if on else 0, 3, 1, (c["obj"] + c["off"]) if on else 0)

    def release():
        for _ in intr.wait(0.3):
            try:
                ps.go(0)
            except ProbeError:
                pass
    hits, seen = [], {}
    try:
        for label, secs, text in [("edge", 15, "STEP 3/4: go to the HOUSE EDGE with the pistol drawn, press Enter, hold L2."),
                                  ("outside", 15, "STEP 4/4: go OUTSIDE with the pistol drawn, press Enter, hold L2.")]:
            ask(text)
            arm(True)
            t0, total = time.time(), 0
            while time.time() - t0 < secs and total < 600:
                for ev in intr.wait(0.5):
                    total += 1
                    ent = {"phase": label, "rip": rva(ev["rip"], base), "t": round(time.time() - t0, 2)}
                    try:
                        ent["stack"] = [rva(a, base) for a in ps.stack(pid, ev["rbp"], ev["rsp"], 64)]
                    except ProbeError:
                        ent["stack"] = []
                    k = (label, ent["rip"], tuple(ent["stack"][:16]))
                    seen[k] = seen.get(k, 0) + 1
                    if seen[k] <= 3:
                        hits.append(ent)
                    try:
                        ps.go(0)
                    except ProbeError:
                        pass
                sys.stdout.write("\r   %d writes" % total)
                sys.stdout.flush()
            arm(False)
            release()
            print()
    finally:
        try:
            arm(False)
        except ProbeError:
            pass
        release()
    report["hits"] = hits
    report["counts"] = [{"phase": k[0], "rip": k[1], "stack": list(k[2]), "n": v} for k, v in seen.items()]
    return report



def find_framewatch2(ps, pid, base, intr):
    """the four per-frame candidates of framewatch, one at a time: which one is written only at the house edge,
    by which code, and what value"""
    report = {"tool": "vi_probe 29 framewatch2", "base": base, "rounds": []}
    ped = struct.unpack("<Q", ps.read(pid, base + PED_PTR, 8))[0]
    comps = player_components(ps, pid, base, ped)
    targets = [("comp16+0x250", 16, 0x250, None), ("comp41+0x440", 41, 0x440, None),
               ("comp75+0x18a8", 75, 0x18A8, None), ("comp12->[+0x418]+0xef4", 12, 0xEF4, 0x418)]
    T = []
    for name, t, off, ptr in targets:
        if t not in comps:
            print("   %s: component missing" % name)
            continue
        a = comps[t][0]
        if ptr is not None:
            a = struct.unpack("<Q", ps.read(pid, a + ptr, 8))[0]
            if not is_heap(a, base):
                print("   %s: pointer not valid" % name)
                continue
        T.append((name, a + off))
    clock = base + 0xE799610

    def release():
        for _ in intr.wait(0.3):
            try:
                ps.go(0)
            except ProbeError:
                pass
    first = True
    for name, addr in T:
        for label in ("edge", "outside"):
            if first or label == "outside" or True:
                ask("%s: %s with the pistol drawn, press Enter, then HOLD L2 (10 s)."
                    % (name, "stand at the HOUSE EDGE" if label == "edge" else "go OUTSIDE"))
            first = False
            hits, seen = [], {}
            ps.watch(0, 1, 3, 1, addr)
            t0, total = time.time(), 0
            try:
                while time.time() - t0 < 10 and total < 400:
                    for ev in intr.wait(0.5):
                        total += 1
                        k = rva(ev["rip"], base)
                        seen[k] = seen.get(k, 0) + 1
                        if seen[k] <= 3:
                            ent = {"rip": k, "regs": ev.get("regs")}
                            try:
                                ent["val"] = struct.unpack("<I", ps.read(pid, addr, 4))[0]
                                ent["clock"] = struct.unpack("<I", ps.read(pid, clock, 4))[0]
                                ent["stack"] = [rva(a, base) for a in ps.stack(pid, ev["rbp"], ev["rsp"], 64)]
                            except ProbeError:
                                pass
                            hits.append(ent)
                        try:
                            ps.go(0)
                        except ProbeError:
                            pass
                    sys.stdout.write("\r   %d writes" % total)
                    sys.stdout.flush()
            finally:
                ps.watch(0, 0, 3, 1, 0)
                release()
            print()
            report["rounds"].append({"target": name, "phase": label, "writes": total, "by_rip": seen, "hits": hits})
    return report


def find_gzone(ps, pid, base, intr):
    """the game's own global data (eboot .data/.bss, 68 MB) outside / inside: words that are set (even for
    a moment) only in the house, or always set outside and not in the house; then who writes them"""
    report = {"tool": "vi_probe 11 gzone", "base": base}
    spans = [(o, min(GZ_CHUNK, GZ_END - o)) for o in range(GZ_START, GZ_END, GZ_CHUNK)]
    ask("STEP 1/4: stand OUTSIDE the house area, FISTS in hand, no menus open. Stand still until it says done "
        "(a few minutes: it reads 68 MB four times).")
    outside = {}
    t0 = time.time()
    for k, (o, n) in enumerate(spans):
        try:
            o_r, a_d = gz_chunk(ps, pid, base, o, n, 4)
            outside[o] = (o_r.to_bytes(n, "little"), a_d.to_bytes(n, "little"))
        except ProbeError:
            pass
        sys.stdout.write("\r   outside %d/%d MB (%d s)" % (k + 1, len(spans), time.time() - t0))
        sys.stdout.flush()
    print()
    ask("STEP 2/4: walk INTO the house area (wheel greyed), no menus open. Stand still until it says done.")
    cands = []
    t0 = time.time()
    for k, (o, n) in enumerate(spans):
        if o not in outside:
            continue
        try:
            i_or, i_and = gz_chunk(ps, pid, base, o, n, 4)
        except ProbeError:
            continue
        ob, ab = outside[o]
        o_or, o_and = int.from_bytes(ob, "little"), int.from_bytes(ab, "little")
        diff = ((i_or & ~o_or) | (o_and & ~i_and)) & ((1 << (n * 8)) - 1)
        if diff:
            db = diff.to_bytes(n, "little")
            ib, iab = i_or.to_bytes(n, "little"), i_and.to_bytes(n, "little")
            pos = 0
            while True:
                pos = _next_nz(db, pos)
                if pos is None:
                    break
                w = pos & ~3
                oo, oa = struct.unpack_from("<I", ob, w)[0], struct.unpack_from("<I", ab, w)[0]
                io, ia = struct.unpack_from("<I", ib, w)[0], struct.unpack_from("<I", iab, w)[0]
                pos = w + 4
                if oo != oa:
                    continue                           # moves outside too
                nb = (io & ~oo) | (oa & ~ia)
                bits = bin(nb).count("1")
                if bits > 4 or (floaty(oo) and floaty(io)):
                    continue
                cands.append({"rva": o + w, "out": oa, "in_or": io, "in_and": ia, "toggles": io != ia})
        sys.stdout.write("\r   inside %d/%d MB (%d s), %d candidates" % (k + 1, len(spans), time.time() - t0, len(cands)))
        sys.stdout.flush()
    print()
    del outside
    print("   %d first candidates" % len(cands))
    # check them again: out / in / out / in, only what holds every time stays
    for c in cands:
        c["o_or"], c["o_and"] = c["out"], c["out"]
        c["i_or"], c["i_and"] = c["in_or"], c["in_and"]
    pages = {}
    for c in cands:
        pages.setdefault(c["rva"] & ~0xFFF, []).append(c)
    for rnd, (label, text) in enumerate([
            ("outside", "CHECK 1/4: walk OUTSIDE the house area again, stand still."),
            ("inside", "CHECK 2/4: walk INTO the house area again, stand still."),
            ("outside", "CHECK 3/4: walk OUTSIDE once more, stand still."),
            ("inside", "CHECK 4/4: walk INTO the house area once more, stand still.")]):
        ask(text)
        t0 = time.time()
        acc = {}                                       # rva -> [or, and]; 6 passes over all pages, spread in time
        plist = list(pages.items())
        for p in range(6):
            for k, (pg, lst) in enumerate(plist):
                try:
                    r = ps.read(pid, base + pg, 0x1000)
                except ProbeError:
                    continue
                for c in lst:
                    v = struct.unpack_from("<I", r, c["rva"] - pg)[0]
                    a = acc.setdefault(c["rva"], [0, 0xFFFFFFFF])
                    a[0] |= v
                    a[1] &= v
            sys.stdout.write("\r   %s: pass %d/6 (%d pages, %d s)" % (label, p + 1, len(plist), time.time() - t0))
            sys.stdout.flush()
        for c in cands:
            if c["rva"] not in acc:
                continue
            v_or, v_and = acc[c["rva"]]
            if label == "outside":
                c["o_or"] |= v_or
                c["o_and"] &= v_and
            else:
                c.setdefault("i_ors", []).append(v_or)
                c.setdefault("i_ands", []).append(v_and)
        print()
        keep = []
        for c in cands:
            new_ok, lost_ok = c["i_or"] & ~c["o_or"], c["o_and"] & ~c["i_and"]
            for io in c.get("i_ors", []):
                new_ok &= io
            for ia in c.get("i_ands", []):
                lost_ok &= ~ia
            new_ok &= ~c["o_or"] & 0xFFFFFFFF
            lost_ok &= c["o_and"]
            if new_ok or lost_ok:
                c["new"], c["lost"] = new_ok, lost_ok
                keep.append(c)
        print("   %d left after this check" % len(keep))
        cands = keep
        pages = {}
        for c in cands:
            pages.setdefault(c["rva"] & ~0xFFF, []).append(c)
        if not cands:
            break

    def score(c):
        s = 0
        if c["i_or"] != c["i_and"]:
            s += 5
        if c["o_and"] == c["o_or"]:
            s += 5                                     # outside never moves
        return s - bin(c["new"] | c["lost"]).count("1")
    cands.sort(key=lambda c: -score(c))
    for c in cands:
        for k in ("i_ors", "i_ands"):
            c.pop(k, None)
    report["candidates"] = cands[:2000]
    report["n_candidates"] = len(cands)
    if not cands:
        return report
    groups = [[c["rva"] for c in cands[i:i + 4]] for i in range(0, min(len(cands), 16), 4)]

    def arm(targets, on):
        for i in range(4):
            a = targets[i] if i < len(targets) else 0
            ps.watch(i, 1 if (on and a) else 0, 3, 1, base + a if (on and a) else 0)

    def release():
        for _ in intr.wait(0.3):
            try:
                ps.go(0)
            except ProbeError:
                pass
    hits, seen = [], {}
    try:
        for label, text in (("inside", "WATCH 1/2: go INTO the house area and stay. Open the weapon wheel now and "
                             "then (%d short rounds of 12 s)." % len(groups)),
                            ("outside", "WATCH 2/2: go OUTSIDE and stay. Open the weapon wheel now and then "
                             "(%d short rounds of 12 s)." % len(groups))):
            ask(text)
            for gi, targets in enumerate(groups):
                arm(targets, True)
                t0, n0 = time.time(), len(hits)
                while time.time() - t0 < 12:
                    for ev in intr.wait(0.5):
                        ent = {"phase": label, "group": gi, "rip": rva(ev["rip"], base),
                               "t": round(time.time() - t0, 2), "regs": ev["regs"]}
                        try:
                            ent["stack"] = [rva(a, base) for a in ps.stack(pid, ev["rbp"], ev["rsp"])]
                        except ProbeError:
                            ent["stack"] = []
                        k = (label, gi, ent["rip"], tuple(ent["stack"][:10]))
                        seen[k] = seen.get(k, 0) + 1
                        if seen[k] <= 3:
                            hits.append(ent)
                        try:
                            ps.go(0)
                        except ProbeError:
                            pass
                    sys.stdout.write("\r   round %d/%d: %d hits" % (gi + 1, len(groups), len(hits) - n0))
                    sys.stdout.flush()
                arm(targets, False)
                release()
            print()
    finally:
        try:
            arm([], False)
        except ProbeError:
            pass
        release()
    report["watched"] = groups
    report["hits"] = hits
    report["counts"] = [{"phase": k[0], "group": k[1], "rip": k[2], "stack": list(k[3]), "n": v}
                        for k, v in seen.items()]
    return report


_NZ = re.compile(b"[^\\x00]")


def _next_nz(b, pos):
    """offset of the next non-zero byte at or after pos, or None"""
    m = _NZ.search(b, pos)
    return m.start() if m else None

REC_POOL = 0xC2FD0E0          # pointer to the entity record pool: +0 data, +8 stride (records: +8 object, +0x10 state, +0x18/+0x20 requests)


def find_equip(ps, pid, base, intr):
    """the player's entity records (the ones whose object is inside the ped) and who writes their requests when
    you pick the pistol outside / try inside"""
    report = {"tool": "vi_probe 12 equip", "base": base}
    ped = struct.unpack("<Q", ps.read(pid, base + PED_PTR, 8))[0]
    if not is_heap(ped, base):
        raise ProbeError("no player character found")
    pool = struct.unpack("<Q", ps.read(pid, base + REC_POOL, 8))[0]
    hdr = ps.read(pid, pool, 0x40)
    data, stride, count = struct.unpack_from("<QII", hdr, 0)
    report.update({"ped": ped, "pool": pool, "data": data, "stride": stride, "count": count, "hdr": hdr.hex()})
    print("   record pool %x: data %x stride %x count %d" % (pool, data, stride, count))
    if not data or not (8 <= stride <= 0x1000):
        raise ProbeError("record pool not as expected (stride %x)" % stride)
    recs = []
    chunk = 0x10000 - 0x10000 % stride
    off = 0
    limit = stride * count if 0 < count < 1000000 else 0x2000000
    while off < limit and len(recs) < 32:
        n = min(chunk, limit - off)
        try:
            buf = ps.read(pid, data + off, n)
        except ProbeError:
            break
        for i in range(0, n - stride + 1, stride):
            o = struct.unpack_from("<Q", buf, i + 8)[0] & ~0xF
            if ped <= o < ped + 0x5000:
                recs.append({"rec": data + off + i, "obj": o, "objoff": o - ped,
                             "raw": buf[i:i + min(stride, 0x40)].hex()})
        off += chunk
        if off % 0x400000 == 0:
            sys.stdout.write("\r   scanned %d MB, %d records of your character" % (off >> 20, len(recs)))
            sys.stdout.flush()
    print("\n   %d records point into your character" % len(recs))
    report["records"] = recs
    if not recs:
        return report
    targets = []
    for r in recs:
        for k in (0x18, 0x20):
            if len(targets) < 4:
                targets.append(r["rec"] + k)

    def arm(on):
        for i, a in enumerate(targets):
            ps.watch(i, 1 if on else 0, 3, 1, a if on else 0)

    def release():
        for _ in intr.wait(0.3):
            try:
                ps.go(0)
            except ProbeError:
                pass
    hits, seen = [], {}
    steps = [("outside", "STEP 1/2: stand OUTSIDE (gun works), fists in hand. During the %d s pick the PISTOL in the "
              "weapon wheel, then fists again, 2-3 times." % EXEC_SECONDS),
             ("inside", "STEP 2/2: go INTO the house area. During the %d s open the wheel and try to pick the PISTOL "
              "2-3 times." % EXEC_SECONDS)]
    try:
        for label, text in steps:
            ask(text)
            arm(True)
            t0, n0 = time.time(), len(hits)
            while time.time() - t0 < EXEC_SECONDS:
                for ev in intr.wait(0.5):
                    ent = {"phase": label, "rip": rva(ev["rip"], base), "t": round(time.time() - t0, 2),
                           "regs": ev["regs"]}
                    try:
                        ent["stack"] = [rva(a, base) for a in ps.stack(pid, ev["rbp"], ev["rsp"])]
                    except ProbeError:
                        ent["stack"] = []
                    k = (label, ent["rip"], tuple(ent["stack"][:10]))
                    seen[k] = seen.get(k, 0) + 1
                    if seen[k] <= 10:
                        hits.append(ent)
                    try:
                        ps.go(0)
                    except ProbeError:
                        pass
                sys.stdout.write("\r   %d hits" % (len(hits) - n0))
                sys.stdout.flush()
            arm(False)
            release()
            print("\r   step done: %d hits          " % (len(hits) - n0))
    finally:
        try:
            arm(False)
        except ProbeError:
            pass
        release()
    report["watched"] = targets
    report["hits"] = hits
    report["counts"] = [{"phase": k[0], "rip": k[1], "stack": list(k[2]), "n": v} for k, v in seen.items()]
    return report


def find_holster(ps, pid, base, intr):
    """who puts the gun away when you walk into the house area with it drawn"""
    report = {"tool": "vi_probe 14 holster", "base": base}
    ped = struct.unpack("<Q", ps.read(pid, base + PED_PTR, 8))[0]
    if not is_heap(ped, base):
        raise ProbeError("no player character found")
    pool = struct.unpack("<Q", ps.read(pid, base + REC_POOL, 8))[0]
    data, stride, count = struct.unpack_from("<QII", ps.read(pid, pool, 0x10), 0)
    rec = None
    if data and 8 <= stride <= 0x1000 and 0 < count < 100000:
        buf = ps.read(pid, data, stride * count)
        for i in range(0, stride * count, stride):
            if struct.unpack_from("<Q", buf, i + 8)[0] & ~0xF == ped:
                rec = data + i
                break
    targets = [ped + 0x28EC] + ([rec + 0x18, rec + 0x20] if rec else [])
    report.update({"ped": ped, "rec": rec, "watched": targets})
    print("   watching your character's weapon flags%s" % (" and its record" if rec else ""))

    def arm(on):
        for i, a in enumerate(targets):
            ps.watch(i, 1 if on else 0, 3, 1, a if on else 0)

    def release():
        for _ in intr.wait(0.3):
            try:
                ps.go(0)
            except ProbeError:
                pass
    hits, seen = [], {}
    steps = [("walkin", 45, "STEP 1/2: stand OUTSIDE near the house area with the PISTOL drawn. Press Enter, then walk "
              "into the house area (the gun gets put away). Then walk out, draw it again and walk in once more."),
             ("outside", 25, "STEP 2/2: go OUTSIDE, switch pistol -> fists -> pistol with the wheel 2-3 times.")]
    try:
        for label, secs, text in steps:
            ask(text)
            arm(True)
            t0, n0 = time.time(), len(hits)
            while time.time() - t0 < secs:
                for ev in intr.wait(0.5):
                    ent = {"phase": label, "rip": rva(ev["rip"], base), "t": round(time.time() - t0, 2),
                           "regs": ev["regs"]}
                    try:
                        ent["stack"] = [rva(a, base) for a in ps.stack(pid, ev["rbp"], ev["rsp"], 64)]
                    except ProbeError:
                        ent["stack"] = []
                    try:
                        ent["flags"] = struct.unpack("<I", ps.read(pid, ped + 0x28EC, 4))[0]
                    except ProbeError:
                        pass
                    k = (label, ent["rip"], tuple(ent["stack"][:12]))
                    seen[k] = seen.get(k, 0) + 1
                    if seen[k] <= 6:
                        hits.append(ent)
                    try:
                        ps.go(0)
                    except ProbeError:
                        pass
                sys.stdout.write("\r   %d hits" % (len(hits) - n0))
                sys.stdout.flush()
            arm(False)
            release()
            print("\r   step done: %d hits          " % (len(hits) - n0))
    finally:
        try:
            arm(False)
        except ProbeError:
            pass
        release()
    report["hits"] = hits
    report["counts"] = [{"phase": k[0], "rip": k[1], "stack": list(k[2]), "n": v} for k, v in seen.items()]
    return report


WT_MAPS = [("req", 0xADB68D0, 0xD0, 12), ("aux", 0xADB68E0, 0x90, 8)]   # weapon job tables: header, group size, slot size
WT_RAW = (0xADB67C0, 0x140)


def wt_snapshot(ps, pid, base):
    """decode the weapon job's hash tables (16 control bytes + 16 slots per group)"""
    snap = {"raw": ps.read(pid, base + WT_RAW[0], WT_RAW[1]).hex()}
    for name, hdr, gsz, ssz in WT_MAPS:
        h = ps.read(pid, base + hdr, 0x10)
        cap, size = struct.unpack_from("<II", h, 0)
        ptr = struct.unpack_from("<Q", h, 8)[0]
        ent = {"cap": cap, "size": size, "ptr": ptr, "items": []}
        if 0 < cap <= 1024 and is_heap(ptr, base):
            try:
                buf = ps.read(pid, ptr, cap * gsz)
            except ProbeError:
                buf = b""
            for g in range(len(buf) // gsz):
                grp = buf[g * gsz:(g + 1) * gsz]
                for i in range(16):
                    if grp[i] < 0x80:
                        ent["items"].append(grp[16 + i * ssz:16 + (i + 1) * ssz].hex())
        ent["items"].sort()
        snap[name] = ent
    return snap


def find_wtable(ps, pid, base):
    """what the per-frame weapon job holds outside vs inside the house area (read only: no breakpoints)"""
    report = {"tool": "vi_probe 16 wtable", "base": base, "snaps": [], "changes": []}

    def snap(label, n=3):
        for k in range(n):
            s = wt_snapshot(ps, pid, base)
            s["label"], s["k"] = label, k
            report["snaps"].append(s)
            print("   %s: req %d items, aux %d items" % (label, len(s["req"]["items"]), len(s["aux"]["items"])))
            time.sleep(1.0)

    ask("STEP 1/3: stand OUTSIDE right next to the house area with the PISTOL drawn, then press Enter and stand still.")
    snap("outside")
    ask("STEP 2/3: press Enter, then walk INTO the house area (the gun gets put away). Walk out, draw it, walk in again. "
        "End INSIDE the house area and stand still. (40 seconds)")
    t0, last = time.time(), None
    while time.time() - t0 < 40:
        try:
            s = wt_snapshot(ps, pid, base)
        except ProbeError:
            time.sleep(0.2)
            continue
        key = (s["req"]["size"], tuple(s["req"]["items"]), s["aux"]["size"], tuple(s["aux"]["items"]), s["raw"])
        if key != last and len(report["changes"]) < 400:
            s["t"] = round(time.time() - t0, 2)
            report["changes"].append(s)
            last = key
        sys.stdout.write("\r   %d changes seen" % len(report["changes"]))
        sys.stdout.flush()
        time.sleep(0.1)
    print()
    snap("inside")
    ask("STEP 3/3: walk back OUTSIDE (out of the house area), draw the pistol, press Enter and stand still.")
    snap("out_again")
    return report


SCRIPT_HEAP = 0xE7C5280          # u64: base of the 16 MB block the script VM writes into (its card table is at 0xE7C5290)
SCRIPT_HEAP_SIZE = 0x1000000
SG_CHUNK = 0x100000


def sg_phase(ps, pid, heap, label, reps=3):
    """read the script block reps times; per 1 MB chunk keep OR and AND of the samples (bits that never moved: OR == AND)"""
    out = []
    for r in range(reps):
        for c in range(SCRIPT_HEAP_SIZE // SG_CHUNK):
            v = int.from_bytes(ps.read(pid, heap + c * SG_CHUNK, SG_CHUNK), "little")
            if r == 0:
                out.append([v, v])
            else:
                out[c][0] |= v
                out[c][1] &= v
            sys.stdout.write("\r   %s: sample %d/%d, %d%%   " % (label, r + 1, reps, (c + 1) * 100 // (SCRIPT_HEAP_SIZE // SG_CHUNK)))
            sys.stdout.flush()
        if r + 1 < reps:
            time.sleep(1.5)
    print()
    return out


def find_sglob(ps, pid, base):
    """script variables (the scripts' shared data block) outside vs inside the house area: read only"""
    report = {"tool": "vi_probe 18 sglob", "base": base}
    heap = struct.unpack("<Q", ps.read(pid, base + SCRIPT_HEAP, 8))[0]
    if not heap or heap % 0x1000 or base <= heap < base + EBOOT_SPAN:
        raise ProbeError("script data block not found (0x%x)" % heap)
    try:
        ps.read(pid, heap, 0x1000)
        ps.read(pid, heap + SCRIPT_HEAP_SIZE - 0x1000, 0x1000)
    except ProbeError:
        raise ProbeError("script data block at 0x%x cannot be read" % heap)
    report["heap"] = heap
    print("   script data block at 0x%x (16 MB)" % heap)
    ask("STEP 1/3: stand OUTSIDE near the house area (pistol drawn is fine), press Enter and stand still ~15 s.")
    o1 = sg_phase(ps, pid, heap, "outside")
    ask("STEP 2/3: walk INTO the house area (gun gets put away), stand still, then press Enter (~15 s).")
    i1 = sg_phase(ps, pid, heap, "inside")
    ask("STEP 3/3: walk back OUTSIDE (same spot as step 1), stand still, then press Enter (~15 s).")
    o2 = sg_phase(ps, pid, heap, "outside again")
    cands = []
    full = (1 << (SG_CHUNK * 8)) - 1
    for c in range(len(o1)):
        unstable = (o1[c][0] ^ o1[c][1]) | (i1[c][0] ^ i1[c][1]) | (o2[c][0] ^ o2[c][1]) | (o1[c][0] ^ o2[c][0])
        diff = (o1[c][0] ^ i1[c][0]) & (full ^ unstable)
        if not diff:
            continue
        db = diff.to_bytes(SG_CHUNK, "little")
        ub = unstable.to_bytes(SG_CHUNK, "little")
        ob = o1[c][0].to_bytes(SG_CHUNK, "little")
        ib = i1[c][0].to_bytes(SG_CHUNK, "little")
        seen = set()
        for m in _NZ.finditer(db):
            w = m.start() & ~3
            if w in seen:
                continue
            seen.add(w)
            if any(ub[w:w + 4]):
                continue
            cands.append({"off": c * SG_CHUNK + w, "out": struct.unpack_from("<I", ob, w)[0],
                          "in": struct.unpack_from("<I", ib, w)[0]})
            if len(cands) >= 20000:
                break
    report["candidates"] = cands
    print("   %d script words differ steadily inside the house area" % len(cands))
    return report


SFORCE_TESTS = [   # sglob run 2026-12-08: script words steady outside, different in the house (offset, outside, inside)
    ("flag word", [(0x334008, 0x0200007C, 0x0200007D)]),
    ("pair 2,2 -> 0,0", [(0x3FE9B8, 2, 0), (0x3FE9BC, 2, 0)]),
    ("3 -> 2 (a)", [(0x491B14, 3, 2)]),
    ("3 -> 2 (b)", [(0x62B9A0, 3, 2)]),
    ("pair 2,4 -> 3,5", [(0x64C900, 2, 3), (0x64C904, 4, 5)]),
    ("3 -> -1", [(0x5EAD18, 3, 0xFFFFFFFF)]),
    ("-1 -> 2 (+ its neighbour)", [(0x66ADA0, 77546987, 0xFFFFFFFF), (0x66ADA4, 0xFFFFFFFF, 2)]),
    ("1 -> 0", [(0x2E44D4, 1, 0)]),
    ("index set 27/-1/3", [(0x541AC4, 27, 0xFFFFFFFF), (0x541D04, 0xFFFFFFFF, 3), (0x59C630, 3, 27)]),
]


def sforce_mode(ps, pid, base):
    """in the house: hold each candidate script word at its outside value, one test at a time"""
    report = {"tool": "vi_probe 18 sforce", "base": base, "tests": []}
    heap = struct.unpack("<Q", ps.read(pid, base + SCRIPT_HEAP, 8))[0]
    if not heap or heap % 0x1000:
        raise ProbeError("script data block not found (0x%x)" % heap)
    report["heap"] = heap
    ask("Go INTO the house area (gun put away) and stay there for the whole test. For each test, open the weapon "
        "wheel, pick the PISTOL and answer y if she actually takes it out, n if not.")
    for i, (name, words) in enumerate(SFORCE_TESTS):
        cur = [struct.unpack("<I", ps.read(pid, heap + off, 4))[0] for off, _, _ in words]
        ent = {"test": name, "now": cur}
        if any(c != inn for c, (_, _, inn) in zip(cur, words)):
            print("   test %d/%d (%s): value is not what it was in the house last time (%s), skipped"
                  % (i + 1, len(SFORCE_TESTS), name, " ".join("%x" % c for c in cur)))
            ent["result"] = "skipped"
            report["tests"].append(ent)
            continue
        h = Holder(ps, pid, [(heap + off, out, inn) for off, out, inn in words])
        time.sleep(0.5)
        try:
            ok = yesno("Test %d/%d (%s) is ON. Pick the PISTOL in the wheel: does she take it out?"
                       % (i + 1, len(SFORCE_TESTS), name))
        finally:
            h.end()
        if h.err:
            print("   (writes stopped: %s)" % h.err)
        ent["result"] = "yes" if ok else "no"
        report["tests"].append(ent)
        if ok:
            print("\n   FOUND: %s" % name)
            break
    else:
        print("\n   none of the tests made the gun come out.")
    return report


REQ_PTR = 0xE820230      # u64 in VI-Patch's own block (branch-trace 6 payload): the main script's request record
REQ_FLAG = 0x30          # byte the main script tests after the wheel closes (set on a pick outside, never inside)


def find_reqwatch(ps, pid, base, intr):
    """who writes the main script's 'equip request' byte when you pick a weapon in the wheel"""
    report = {"tool": "vi_probe 19 reqwatch", "base": base}
    ptr = struct.unpack("<Q", ps.read(pid, base + REQ_PTR, 8))[0]
    if not ptr:
        print("   The payload has not found the request record yet. Stand OUTSIDE, open the weapon wheel and pick a")
        print("   weapon, then pick another one (2 picks). Waiting up to 90 s...")
        t0 = time.time()
        while not ptr and time.time() - t0 < 90:
            time.sleep(1)
            ptr = struct.unpack("<Q", ps.read(pid, base + REQ_PTR, 8))[0]
            sys.stdout.write("\r   %d s " % (time.time() - t0))
            sys.stdout.flush()
        print()
    if not ptr or ptr % 8:
        raise ProbeError("request record still not found. Is vi-patch-branchtrace6.elf the payload that was sent "
                         "(its log /data/vi-patch/nativetrace.log should say 1.9.9r-br6)?")
    target = ptr + REQ_FLAG
    report.update({"ptr": ptr, "target": target})
    print("   request record at 0x%x, watching its flag byte" % ptr)

    def arm(on):
        ps.watch(0, 1 if on else 0, 0, 1, target if on else 0)   # 1 byte, write

    def release():
        for _ in intr.wait(0.3):
            try:
                ps.go(0)
            except ProbeError:
                pass
    hits, seen = [], {}
    steps = [("outside", 35, "STEP 1/2: stand OUTSIDE. Press Enter, then pick the PISTOL in the wheel, switch to fists, "
                             "pick the pistol again (3 picks, a few seconds apart)."),
             ("inside", 35, "STEP 2/2: go INTO the house area. Press Enter, then pick the PISTOL in the wheel 3 times.")]
    try:
        for label, secs, text in steps:
            ask(text)
            arm(True)
            t0, n0 = time.time(), len(hits)
            while time.time() - t0 < secs:
                for ev in intr.wait(0.5):
                    ent = {"phase": label, "rip": rva(ev["rip"], base), "t": round(time.time() - t0, 2), "regs": ev["regs"]}
                    try:
                        ent["stack"] = [rva(a, base) for a in ps.stack(pid, ev["rbp"], ev["rsp"], 64)]
                    except ProbeError:
                        ent["stack"] = []
                    try:
                        ent["rec"] = ps.read(pid, ptr, 0x80).hex()
                    except ProbeError:
                        pass
                    k = (label, ent["rip"], tuple(ent["stack"][:12]))
                    seen[k] = seen.get(k, 0) + 1
                    if seen[k] <= 6:
                        hits.append(ent)
                    try:
                        ps.go(0)
                    except ProbeError:
                        pass
                sys.stdout.write("\r   %d hits" % (len(hits) - n0))
                sys.stdout.flush()
            arm(False)
            release()
            print("\r   step done: %d hits          " % (len(hits) - n0))
    finally:
        try:
            arm(False)
        except ProbeError:
            pass
        release()
    report["hits"] = hits
    report["counts"] = [{"phase": k[0], "rip": k[1], "stack": list(k[2]), "n": v} for k, v in seen.items()]
    return report


SLOT_PTR = 0xE820340     # u64 in VI-Patch's own block (call-trace 7+ payload): the engine callback slot of the equip chain
SLOT_EVT = 0x28          # event hash field (0x10e32217 low dword when the equip chain is posted)


def find_slotwatch(ps, pid, base, intr):
    """who posts the 'weapon picked' event into the engine callback slot"""
    report = {"tool": "vi_probe 29 slotwatch", "base": base}
    slot = struct.unpack("<Q", ps.read(pid, base + SLOT_PTR, 8))[0]
    if not slot:
        print("   The payload has not seen the slot yet. Stand OUTSIDE and pick the pistol in the wheel once "
              "(switch to fists first). Waiting up to 90 s...")
        t0 = time.time()
        while not slot and time.time() - t0 < 90:
            time.sleep(1)
            slot = struct.unpack("<Q", ps.read(pid, base + SLOT_PTR, 8))[0]
        print()
    if not slot:
        raise ProbeError("slot not found: is vi-patch-calltrace-7.elf (or newer) the payload?")
    report["slot"] = slot
    print("   callback slot at 0x%x, watching its event field" % slot)

    def arm(on):
        ps.watch(0, 1 if on else 0, 3, 1, slot + SLOT_EVT if on else 0)        # 4 bytes, write
        ps.watch(1, 1 if on else 0, 3, 1, slot + 0x98 if on else 0)

    def release():
        for _ in intr.wait(0.3):
            try:
                ps.go(0)
            except ProbeError:
                pass
    hits, seen = [], {}
    steps = [("outside", 35, "STEP 1/2: stand OUTSIDE. Press Enter, then: fists, pistol, fists, pistol "
                             "(pick the PISTOL 2-3 times, a few seconds apart)."),
             ("inside", 35, "STEP 2/2: go INTO the house area. Press Enter, then pick the PISTOL in the wheel 3 times.")]
    try:
        for label, secs, text in steps:
            ask(text)
            arm(True)
            t0, n0, total = time.time(), len(hits), 0
            while time.time() - t0 < secs and total < 1500:
                for ev in intr.wait(0.5):
                    total += 1
                    ent = {"phase": label, "rip": rva(ev["rip"], base), "t": round(time.time() - t0, 2)}
                    try:
                        ent["slot"] = ps.read(pid, slot, 0xA8).hex()
                    except ProbeError:
                        pass
                    try:
                        ent["stack"] = [rva(a, base) for a in ps.stack(pid, ev["rbp"], ev["rsp"], 64)]
                    except ProbeError:
                        ent["stack"] = []
                    k = (label, ent["rip"], tuple(ent["stack"][:12]))
                    seen[k] = seen.get(k, 0) + 1
                    if seen[k] <= 8:
                        hits.append(ent)
                    try:
                        ps.go(0)
                    except ProbeError:
                        pass
                sys.stdout.write("\r   %d writes" % total)
                sys.stdout.flush()
            arm(False)
            release()
            print("\r   step done: %d hits          " % (len(hits) - n0))
    finally:
        try:
            arm(False)
        except ProbeError:
            pass
        release()
    report["hits"] = hits
    report["counts"] = [{"phase": k[0], "rip": k[1], "stack": list(k[2]), "n": v} for k, v in seen.items()]
    return report


FIRE_PTR = 0xE811F10


def find_firewatch(ps, pid, base, intr):
    """who queues the fire event (byte +0x1020 of the ped's fire-event holder): outside shots vs house edge"""
    report = {"tool": "vi_probe 29 firewatch", "base": base}
    obj = struct.unpack("<Q", ps.read(pid, base + FIRE_PTR, 8))[0]
    if not obj:
        print("   The payload has not seen a shot yet. Stand OUTSIDE, draw the pistol and fire ONE shot. Waiting up to 90 s...")
        t0 = time.time()
        while not obj and time.time() - t0 < 90:
            time.sleep(1)
            obj = struct.unpack("<Q", ps.read(pid, base + FIRE_PTR, 8))[0]
        print()
    if not obj:
        raise ProbeError("fire holder not found: is vi-patch-firewatch-1.elf the payload, and did she fire outside?")
    report["holder"] = obj
    print("   fire-event holder at 0x%x, watching its event count" % obj)

    def arm(on):
        ps.watch(0, 1 if on else 0, 3, 1, obj + 0x1020 if on else 0)      # 4 bytes, write
        ps.watch(1, 1 if on else 0, 3, 1, obj + 0x1018 if on else 0)

    def release():
        for _ in intr.wait(0.3):
            try:
                ps.go(0)
            except ProbeError:
                pass
    hits, seen = [], {}
    steps = [("outside", 30, "STEP 1/2: stay OUTSIDE with the pistol out. Press Enter, then aim (L2) and fire 5 shots, one per second."),
             ("inside", 30, "STEP 2/2: go to the HOUSE EDGE, draw the pistol. Press Enter, then hold L2 and press R2 5 times.")]
    try:
        for label, secs, text in steps:
            ask(text)
            arm(True)
            t0, n0, total = time.time(), len(hits), 0
            while time.time() - t0 < secs and total < 1500:
                for ev in intr.wait(0.5):
                    total += 1
                    ent = {"phase": label, "rip": rva(ev["rip"], base), "t": round(time.time() - t0, 2)}
                    try:
                        ent["stack"] = [rva(a, base) for a in ps.stack(pid, ev["rbp"], ev["rsp"], 64)]
                    except ProbeError:
                        ent["stack"] = []
                    k = (label, ent["rip"], tuple(ent["stack"][:16]))
                    seen[k] = seen.get(k, 0) + 1
                    if seen[k] <= 4:
                        hits.append(ent)
                    try:
                        ps.go(0)
                    except ProbeError:
                        pass
                sys.stdout.write("\r   %d writes" % total)
                sys.stdout.flush()
            arm(False)
            release()
            print("\r   step done: %d hits          " % (len(hits) - n0))
    finally:
        try:
            arm(False)
        except ProbeError:
            pass
        release()
    report["hits"] = hits
    report["counts"] = [{"phase": k[0], "rip": k[1], "stack": list(k[2]), "n": v} for k, v in seen.items()]
    return report


AIMPATH_FN = (0x3293AE0, 0x3298CA0)           # the on-foot task's state function that starts the aim action
AIMPATH_CTOR = 0x329A140                      # the aim action's constructor (called from two places in it)
AIMPATH_ROUNDS = [[0x3293AE0, 0x3295695, 0x3296EA1, 0x329A140],
                  [0x32956A5, 0x32956E3, 0x3296F00, 0x3296F38],
                  [0x3297241, 0x329726F, 0x329727C, 0x3296F28]]
REGN = ["r15", "r14", "r13", "r12", "r11", "r10", "r9", "r8", "rdi", "rsi", "rbp", "rbx", "rdx", "rcx", "rax"]


def find_aimpath(ps, pid, base, intr):
    """which branches of the on-foot task's aim decision run for the player when she aims outside and at the
    house edge (execute breakpoints, 4 per round), with the objects the branches test"""
    report = {"tool": "vi_probe 30 aimpath", "base": base, "rounds": AIMPATH_ROUNDS, "hits": [], "counts": []}
    ped = struct.unpack("<Q", ps.read(pid, base + PED_PTR, 8))[0]
    report["ped"] = ped
    seen = {}

    def task_of(rip_r, regs, rbp):
        if rip_r in (AIMPATH_FN[0], AIMPATH_CTOR):
            return regs[8]                                    # rdi
        try:
            return struct.unpack("<Q", ps.read(pid, rbp - 0x318, 8))[0]
        except ProbeError:
            return 0

    def arm(addrs, on):
        for i, r in enumerate(addrs):
            ps.watch(i, 1 if on else 0, 0, 0, (base + r) if on else 0)

    def release():
        for _ in intr.wait(0.3):
            try:
                ps.go(0)
            except ProbeError:
                pass

    steps = [("outside", "OUTSIDE (gun works): pistol drawn. Press Enter, then keep HOLDING L2 (aim) and tap R2 a "
              "few times until it says done."),
             ("edge", "HOUSE EDGE (gun drawn but no aim): stand where she can't aim. Press Enter, then keep HOLDING "
              "L2 and tap R2 a few times until it says done.")]
    try:
        for ri, addrs in enumerate(AIMPATH_ROUNDS):
            print("\n=== Round %d of %d: %s ===" % (ri + 1, len(AIMPATH_ROUNDS), " ".join("%x" % a for a in addrs)))
            for label, text in steps:
                ask("STEP %d/%d: %s" % (ri * 2 + (1 if label == "outside" else 2), len(AIMPATH_ROUNDS) * 2, text))
                arm(addrs, True)
                t0, total, mine = time.time(), 0, 0
                while time.time() - t0 < 12 and total < 4000:
                    for ev in intr.wait(0.5):
                        total += 1
                        rr = rva(ev["rip"], base)
                        regs = ev["regs"]
                        task = task_of(rr, regs, ev["rbp"])
                        try:
                            tped = struct.unpack("<Q", ps.read(pid, task + 0x10, 8))[0] if task else 0
                        except ProbeError:
                            tped = 0
                        who = "player" if tped == ped else "other"
                        k = ("r%d_%s" % (ri + 1, label), rr, who, regs[9] & 0xFF if rr == AIMPATH_FN[0] else -1)
                        seen[k] = seen.get(k, 0) + 1
                        if who == "player":
                            mine += 1
                        if who == "player" and seen[k] <= 3:
                            ent = {"phase": k[0], "rip": rr, "who": who, "task": task,
                                   "regs": dict(zip(REGN, regs)), "t": round(time.time() - t0, 2)}
                            try:
                                ent["stack"] = [rva(a, base) for a in ps.stack(pid, ev["rbp"], ev["rsp"], 24)]
                            except ProbeError:
                                ent["stack"] = []
                            mem = {}
                            for nm, v in list(zip(REGN, regs)) + [("task", task)]:
                                if nm in ("rax", "rbx", "rdi", "r12", "r13", "r14", "r15", "task") and is_heap(v, base):
                                    try:
                                        mem[nm] = ps.read(pid, v, 0x400).hex()
                                    except ProbeError:
                                        pass
                            ent["mem"] = mem
                            report["hits"].append(ent)
                        try:
                            ps.go(0)
                        except ProbeError:
                            pass
                    sys.stdout.write("\r   %d stops, %d for her" % (total, mine))
                    sys.stdout.flush()
                arm(addrs, False)
                release()
                print()
    finally:
        try:
            arm(AIMPATH_ROUNDS[0], False)
        except ProbeError:
            pass
        release()
    report["counts"] = [{"phase": k[0], "rip": k[1], "who": k[2], "esi": k[3], "n": v} for k, v in seen.items()]
    return report


RET_FN = 0x2406950                            # HUD crosshair element: sends its changed values (sfIsWeaponReady etc.)


def find_reticle(ps, pid, base, intr):
    """the crosshair HUD element: catch it when it sends changed values (entry of its send function), then watch its
    'weapon ready' byte (+0x194: no-fire circle vs normal crosshair) and its changed-values mask (+0x14C)"""
    report = {"tool": "vi_probe 32 reticle", "base": base, "stage1": [], "hits": [], "counts": []}

    def release():
        for _ in intr.wait(0.3):
            try:
                ps.go(0)
            except ProbeError:
                pass

    def off():
        for i in range(2):
            try:
                ps.watch(i, 0, 0, 0, 0)
            except ProbeError:
                pass

    huds = {}
    try:
        ask("STEP 1/2: pistol drawn, stand at the HOUSE EDGE. Press Enter, then HOLD L2 and slowly walk in and out "
            "so the crosshair keeps switching between the circle-with-a-slash and the normal crosshair, "
            "until it says done (up to 30 s).")
        ps.watch(0, 1, 0, 0, base + RET_FN)
        t0 = time.time()
        while time.time() - t0 < 30 and len(report["stage1"]) < 40:
            for ev in intr.wait(0.5):
                rdi = ev["regs"][8]
                ent = {"rdi": rdi, "t": round(time.time() - t0, 2)}
                try:
                    blk = ps.read(pid, rdi + 0x140, 0x60)
                    ent["mask"] = struct.unpack_from("<I", blk, 0xC)[0]
                    ent["ready"] = blk[0x54]
                    ent["blk"] = blk.hex()
                except ProbeError:
                    pass
                try:
                    ent["stack"] = [rva(a, base) for a in ps.stack(pid, ev["rbp"], ev["rsp"], 16)]
                except ProbeError:
                    ent["stack"] = []
                report["stage1"].append(ent)
                if is_heap(rdi, base):
                    huds[rdi] = huds.get(rdi, 0) + (1 if ent.get("mask", 0) & 0x2000000 else 0) * 100 + 1
                print("   crosshair sent: obj %x mask %08x ready %s" % (rdi, ent.get("mask", 0), ent.get("ready")))
                try:
                    ps.go(0)
                except ProbeError:
                    pass
        off()
        release()
    finally:
        off()
        release()
    if not huds:
        print("   the crosshair element never sent anything while recording; send the file anyway")
        return report
    hud = max(huds, key=huds.get)
    report["hud"] = hud
    print("   watching crosshair element %x" % hud)

    seen = {}
    try:
        ask("STEP 2/2: same again at the HOUSE EDGE: press Enter, HOLD L2 and walk in and out so the crosshair "
            "switches between the slashed circle and the normal one, until it says done (25 s).")
        ps.watch(0, 1, 0, 1, hud + 0x194)               # 1 byte, write: weapon ready
        ps.watch(1, 1, 3, 1, hud + 0x14C)               # 4 bytes, write: changed-values mask
        t0, total = time.time(), 0
        while time.time() - t0 < 25 and total < 600:
            for ev in intr.wait(0.5):
                total += 1
                rr = rva(ev["rip"], base)
                try:
                    blk = ps.read(pid, hud + 0x14C, 0x4C)
                    mask, ready = struct.unpack_from("<I", blk, 0)[0], blk[0x48]
                except ProbeError:
                    mask, ready = None, None
                try:
                    stk = [rva(a, base) for a in ps.stack(pid, ev["rbp"], ev["rsp"], 40)]
                except ProbeError:
                    stk = []
                k = (rr, ready, tuple(stk[:12]))
                seen[k] = seen.get(k, 0) + 1
                if seen[k] <= 3:
                    report["hits"].append({"rip": rr, "ready": ready, "mask": mask, "t": round(time.time() - t0, 2),
                                           "stack": stk, "regs": dict(zip(REGN, ev["regs"]))})
                    print("   ready=%s mask=%s by %x" % (ready, "%08x" % mask if mask is not None else "?", rr))
                try:
                    ps.go(0)
                except ProbeError:
                    pass
        off()
        release()
    finally:
        off()
        release()
    report["counts"] = [{"rip": k[0], "ready": k[1], "stack": list(k[2]), "n": v} for k, v in seen.items()]
    return report


DEF_ROUNDS = [[0x5346ACB, 0x5346B79, 0x5346B17, 0x53460B0],
              [0x53436EF, 0x5346B19, 0x5346ADE, 0x5346A93]]


def find_defpath(ps, pid, base, intr):
    """which branch of the crosshair code (fn 0x5343190) turns the crosshair 'defensive' (the no-fire circle) at the
    house edge but not outside; records the weapon object's flags (+0x15F0..) each time"""
    report = {"tool": "vi_probe 33 defpath", "base": base, "rounds": DEF_ROUNDS, "hits": [], "counts": []}
    seen = {}

    def arm(addrs, on):
        for i, r in enumerate(addrs):
            ps.watch(i, 1 if on else 0, 0, 0, (base + r) if on else 0)

    def release():
        for _ in intr.wait(0.3):
            try:
                ps.go(0)
            except ProbeError:
                pass

    steps = [("edge", "HOUSE EDGE: pistol drawn, stand where the crosshair shows the slashed circle. Press Enter, "
              "then HOLD L2 aiming at the street (not at people) until it says done."),
             ("outside", "OUTSIDE: pistol drawn, where the crosshair is normal. Press Enter, then HOLD L2 aiming at "
              "the street (not at people) until it says done.")]
    try:
        for ri, addrs in enumerate(DEF_ROUNDS):
            print("\n=== Round %d of %d ===" % (ri + 1, len(DEF_ROUNDS)))
            for si, (label, text) in enumerate(steps):
                ask("STEP %d/%d: %s" % (ri * 2 + si + 1, len(DEF_ROUNDS) * 2, text))
                arm(addrs, True)
                t0, total = time.time(), 0
                while time.time() - t0 < 10 and total < 800:
                    for ev in intr.wait(0.5):
                        total += 1
                        rr = rva(ev["rip"], base)
                        k = ("r%d_%s" % (ri + 1, label), rr)
                        seen[k] = seen.get(k, 0) + 1
                        if seen[k] <= 3:
                            ent = {"phase": k[0], "rip": rr, "regs": dict(zip(REGN, ev["regs"])),
                                   "t": round(time.time() - t0, 2)}
                            try:
                                wo = struct.unpack("<Q", ps.read(pid, ev["rbp"] - 0x270, 8))[0]
                                ped = struct.unpack("<Q", ps.read(pid, ev["rbp"] - 0x200, 8))[0]
                                ent["wobj"], ent["ped"] = wo, ped
                                if is_heap(wo, base):
                                    ent["w15e0"] = ps.read(pid, wo + 0x15E0, 0x30).hex()
                            except ProbeError:
                                pass
                            try:
                                ent["stack"] = [rva(a, base) for a in ps.stack(pid, ev["rbp"], ev["rsp"], 16)]
                            except ProbeError:
                                ent["stack"] = []
                            report["hits"].append(ent)
                        try:
                            ps.go(0)
                        except ProbeError:
                            pass
                    sys.stdout.write("\r   %d stops" % total)
                    sys.stdout.flush()
                arm(addrs, False)
                release()
                print()
    finally:
        try:
            arm(DEF_ROUNDS[0], False)
        except ProbeError:
            pass
        release()
    report["counts"] = [{"phase": k[0], "rip": k[1], "n": v} for k, v in seen.items()]
    print("\n   summary (stops per place):")
    for k, v in sorted(seen.items()):
        print("     %-12s %x  %d" % (k[0], k[1], v))
    return report


def find_npcwatch(ps, pid, base, intr):
    """aiming (L2) at an NPC in the house area: is the attack-anyone fix answering for her (counter 0xE81F900,
    player pointer vs the HUD's ped), and which code sets the no-fire bytes +0x15F0..+0x15F3 of her targeting object"""
    report = {"tool": "vi_probe 34 npcwatch", "base": base, "hits": [], "counts": []}

    def release():
        for _ in intr.wait(0.3):
            try:
                ps.go(0)
            except ProbeError:
                pass

    def off():
        try:
            ps.watch(0, 0, 0, 0, 0)
        except ProbeError:
            pass

    def cnt():
        try:
            return struct.unpack("<I", ps.read(pid, base + 0xE81F900, 4))[0]
        except ProbeError:
            return None
    report["player_ptr"] = struct.unpack("<Q", ps.read(pid, base + PED_PTR, 8))[0]
    report["atk_jump"] = ps.read(pid, base + 0x2C48330, 6).hex()
    report["count_start"] = cnt()
    print("   player %x, attack check start bytes %s, forced-yes count %s" % (report["player_ptr"], report["atk_jump"],
                                                                          report["count_start"]))
    wobj = None
    try:
        ask("STEP 1/2: in the house area, pistol drawn. Press Enter, then HOLD L2 aiming at an NPC (slashed circle "
            "showing) until it says done.")
        ps.watch(0, 1, 0, 0, base + 0x53436EF)
        t0 = time.time()
        while time.time() - t0 < 15 and wobj is None:
            for ev in intr.wait(0.5):
                if wobj is None:
                    wobj = ev["regs"][8]
                    try:
                        report["hud_ped"] = struct.unpack("<Q", ps.read(pid, ev["rbp"] - 0x200, 8))[0]
                    except ProbeError:
                        pass
                try:
                    ps.go(0)
                except ProbeError:
                    pass
        off()
        release()
    finally:
        off()
        release()
    report["wobj"] = wobj
    print("   targeting object %s, HUD ped %x" % ("%x" % wobj if wobj else "not found", report.get("hud_ped", 0)))
    if not wobj:
        return report
    seen = {}
    try:
        ask("STEP 2/2: keep aiming with L2 at the NPC (slashed circle showing): press Enter and HOLD L2 on them "
            "until it says done (15 s).")
        ps.watch(0, 1, 3, 1, wobj + 0x15F0)
        t0, total = time.time(), 0
        while time.time() - t0 < 15 and total < 3000:
            for ev in intr.wait(0.5):
                total += 1
                rr = rva(ev["rip"], base)
                try:
                    v = ps.read(pid, wobj + 0x15F0, 4).hex()
                except ProbeError:
                    v = None
                k = (rr, v)
                seen[k] = seen.get(k, 0) + 1
                if seen[k] <= 3:
                    try:
                        stk = [rva(a, base) for a in ps.stack(pid, ev["rbp"], ev["rsp"], 16)]
                    except ProbeError:
                        stk = []
                    report["hits"].append({"rip": rr, "bytes": v, "stack": stk, "regs": dict(zip(REGN, ev["regs"]))})
                try:
                    ps.go(0)
                except ProbeError:
                    pass
            sys.stdout.write("\r   %d writes" % total)
            sys.stdout.flush()
        off()
        release()
    finally:
        off()
        release()
    report["count_end"] = cnt()
    report["counts"] = [{"rip": k[0], "bytes": k[1], "n": v} for k, v in seen.items()]
    print("\n   forced-yes count now %s" % report["count_end"])
    for k, v in sorted(seen.items(), key=lambda x: -x[1])[:12]:
        print("     by %x -> bytes %s  x%d" % (k[0], k[1], v))
    return report


REQ_CTOR = 0x56C3D30                          # weapon pick / holster request constructor


def find_doorwatch(ps, pid, base, intr):
    """who makes the weapon request that puts the gun away at the building door, and whether picking the pistol
    inside makes any request at all (execute breakpoint on the request constructor, deep call chains)"""
    report = {"tool": "vi_probe 35 doorwatch", "base": base, "hits": [], "counts": []}
    seen = {}

    def release():
        for _ in intr.wait(0.3):
            try:
                ps.go(0)
            except ProbeError:
                pass

    def off():
        try:
            ps.watch(0, 0, 0, 0, 0)
        except ProbeError:
            pass
    steps = [("outside", 20, "OUTSIDE, gun put away. Press Enter, then open the wheel and pick the PISTOL so she "
              "draws it, put it away, pick it again (2-3 times in 20 s)."),
             ("door", 20, "Stand OUTSIDE near the door with the pistol DRAWN. Press Enter, then walk through the "
              "door until she puts it away (20 s)."),
             ("inside", 20, "INSIDE the building. Press Enter, then open the wheel and try to pick the PISTOL "
              "2-3 times (20 s).")]
    try:
        for i, (label, secs, text) in enumerate(steps):
            ask("STEP %d/3: %s" % (i + 1, text))
            ps.watch(0, 1, 0, 0, base + REQ_CTOR)
            t0, total = time.time(), 0
            while time.time() - t0 < secs and total < 300:
                for ev in intr.wait(0.5):
                    total += 1
                    try:
                        stk = [rva(a, base) for a in ps.stack(pid, ev["rbp"], ev["rsp"], 40)]
                    except ProbeError:
                        stk = []
                    k = (label, tuple(stk[:14]))
                    seen[k] = seen.get(k, 0) + 1
                    if seen[k] <= 3:
                        report["hits"].append({"phase": label, "t": round(time.time() - t0, 2), "stack": stk,
                                               "regs": dict(zip(REGN, ev["regs"]))})
                    try:
                        ps.go(0)
                    except ProbeError:
                        pass
                sys.stdout.write("\r   %d requests" % total)
                sys.stdout.flush()
            off()
            release()
            print()
    finally:
        off()
        release()
    report["counts"] = [{"phase": k[0], "stack": list(k[1]), "n": v} for k, v in seen.items()]
    for k, v in seen.items():
        print("   %-8s x%-3d %s" % (k[0], v, " ".join("%x" % a for a in k[1][:6] if a)))
    return report


SHOT_TARGETS = [(0x7BBC8B6, "gun fire request"), (0x329A140, "aim action started"),
                (0x3530140, "put-away request"), (0x7BADE54, "shot check said blocked")]


def find_shotwatch(ps, pid, base, intr):
    """press R2 once a second outside and inside the building: how many presses reach the gun's fire request, how
    often the aim action restarts, whether anything still asks to put the gun away, and whether the shot check blocks"""
    report = {"tool": "vi_probe 36 shotwatch", "base": base, "targets": [t for t, _ in SHOT_TARGETS], "events": [],
              "hits": []}
    seen = {}

    def arm(on):
        for i, (r, _) in enumerate(SHOT_TARGETS):
            ps.watch(i, 1 if on else 0, 0, 0, (base + r) if on else 0)

    def release():
        for _ in intr.wait(0.3):
            try:
                ps.go(0)
            except ProbeError:
                pass
    names = dict(SHOT_TARGETS)
    steps = [("outside", "OUTSIDE: pistol drawn. Press Enter, then HOLD L2 and press R2 once every second, 10 times. "
              "Count how many bullets came out (20 s)."),
             ("inside", "INSIDE the building: pistol drawn. Press Enter, then HOLD L2 and press R2 once every second, "
              "10 times. Count how many bullets came out (20 s).")]
    try:
        for label, text in steps:
            ask(text)
            arm(True)
            t0, total = time.time(), 0
            while time.time() - t0 < 20 and total < 2000:
                for ev in intr.wait(0.5):
                    total += 1
                    rr = rva(ev["rip"], base)
                    t = round(time.time() - t0, 2)
                    report["events"].append([label, rr, t])
                    k = (label, rr)
                    seen[k] = seen.get(k, 0) + 1
                    if seen[k] <= 4:
                        try:
                            stk = [rva(a, base) for a in ps.stack(pid, ev["rbp"], ev["rsp"], 24)]
                        except ProbeError:
                            stk = []
                        report["hits"].append({"phase": label, "rip": rr, "t": t, "stack": stk,
                                               "regs": dict(zip(REGN, ev["regs"]))})
                    try:
                        ps.go(0)
                    except ProbeError:
                        pass
                sys.stdout.write("\r   %d stops" % total)
                sys.stdout.flush()
            arm(False)
            release()
            print()
            try:
                report["bullets_" + label] = int(input("   How many bullets came out? ").strip() or -1)
            except ValueError:
                report["bullets_" + label] = -1
    finally:
        try:
            arm(False)
        except ProbeError:
            pass
        release()
    report["counts"] = [{"phase": k[0], "rip": k[1], "n": v} for k, v in seen.items()]
    print("\n   summary:")
    for label, _ in steps:
        print("   %s (%s bullets):" % (label, report.get("bullets_" + label)))
        for r, nm in SHOT_TARGETS:
            print("     %-26s %d" % (nm, seen.get((label, r), 0)))
    return report


FS_POINTS = [(0x7BAEED8, 11), (0x7BB041A, 1)]    # right after the two calls of 0x28699C0: (rva, register index of the object)


def find_firestate(ps, pid, base, intr):
    """snapshots of the gun-control object updated by 0x28699C0 while the trigger is held, outside (fires) and inside
    the building (does not fire); the bytes that differ are the fire block"""
    report = {"tool": "vi_probe 37 firestate", "base": base, "snaps": {}}
    ped = struct.unpack("<Q", ps.read(pid, base + PED_PTR, 8))[0]
    report["ped"] = ped

    def arm(on):
        for i, (r, _) in enumerate(FS_POINTS):
            ps.watch(i, 1 if on else 0, 0, 0, (base + r) if on else 0)

    def release():
        for _ in intr.wait(0.3):
            try:
                ps.go(0)
            except ProbeError:
                pass
    steps = [("outside", "OUTSIDE (fires): LMG drawn. Press Enter, then HOLD L2 and HOLD R2 (keep shooting) until it "
              "says done (10 s)."),
             ("inside", "INSIDE the building (does not fire): LMG drawn. Press Enter, then HOLD L2 and HOLD R2 until "
              "it says done (10 s)."),
             ("inside_noR2", "INSIDE, same place: press Enter, then HOLD only L2 (no R2) until it says done (10 s).")]
    try:
        for label, text in steps:
            ask(text)
            snaps = []
            arm(True)
            t0 = time.time()
            while time.time() - t0 < 10 and len(snaps) < 60:
                for ev in intr.wait(0.5):
                    rr = rva(ev["rip"], base)
                    obj = ev["regs"][dict(FS_POINTS)[rr]] if rr in dict(FS_POINTS) else 0
                    try:
                        owner = struct.unpack("<Q", ps.read(pid, obj + 8, 8))[0] if is_heap(obj, base) else 0
                        if owner == ped and len(snaps) < 60:
                            snaps.append({"rip": rr, "obj": obj, "t": round(time.time() - t0, 2),
                                          "b": ps.read(pid, obj, 0x200).hex()})
                    except ProbeError:
                        pass
                    try:
                        ps.go(0)
                    except ProbeError:
                        pass
                sys.stdout.write("\r   %d snapshots" % len(snaps))
                sys.stdout.flush()
            arm(False)
            release()
            print()
            report["snaps"][label] = snaps
    finally:
        try:
            arm(False)
        except ProbeError:
            pass
        release()
    # bytes steady within each phase but different between outside and inside
    def steady(label):
        ss = [bytes.fromhex(x["b"]) for x in report["snaps"].get(label, [])]
        if not ss:
            return {}
        return {i: ss[0][i] for i in range(0x200) if all(s[i] == ss[0][i] for s in ss)}
    o, i_ = steady("outside"), steady("inside")
    diff = sorted(k for k in o if k in i_ and o[k] != i_[k])
    report["diff"] = [[k, o[k], i_[k]] for k in diff]
    print("   bytes that differ (offset: outside -> inside):")
    for k in diff[:40]:
        print("     +%03x: %02x -> %02x" % (k, o[k], i_[k]))
    return report


# (rva, register index holding the aim task, or -1 = not filtered); task+0x10 = her ped
SP_ROUNDS = [[(0x285E2EC, 1), (0x285E2FC, 1), (0x285E349, 1), (0x2868FE0, 8)],
             [(0x285E3C0, 1), (0x285E3F3, 1), (0x285E4DA, 1), (0x7B95DC6, -1)],
             [(0x285E5A9, 1), (0x285E5BD, 1), (0x285E3D8, 1), (0x2860FEC, 8)]]


DP_ROUNDS = [[(0x2860FEC, 8), (0x2861096, 11), (0x28611D2, 11), (0x2861230, 11)],
             [(0x2861024, 11), (0x2861027, 11), (0x286108A, 11), (0x286182E, -1)]]


def find_shootpath(ps, pid, base, intr, rounds=None, tool="vi_probe 38 shootpath"):
    """which forks of the aim action's update run for her while the trigger is held, outside (fires) and inside the
    building (does not fire); execute breakpoints, 4 per round"""
    SP = rounds or SP_ROUNDS
    report = {"tool": tool, "base": base, "rounds": [[r for r, _ in rd] for rd in SP],
              "counts": [], "hits": []}
    ped = struct.unpack("<Q", ps.read(pid, base + PED_PTR, 8))[0]
    seen = {}

    def arm(rd, on):
        for i, (r, _) in enumerate(rd):
            ps.watch(i, 1 if on else 0, 0, 0, (base + r) if on else 0)

    def release():
        for _ in intr.wait(0.3):
            try:
                ps.go(0)
            except ProbeError:
                pass
    steps = [("outside", "OUTSIDE (fires): LMG drawn. Press Enter, then HOLD L2 and HOLD R2 until it says done (8 s)."),
             ("inside", "INSIDE the building (no fire): LMG drawn. Press Enter, then HOLD L2 and HOLD R2 until it "
              "says done (8 s).")]
    try:
        for ri, rd in enumerate(SP):
            regof = dict(rd)
            print("\n=== Round %d of %d ===" % (ri + 1, len(SP)))
            for si, (label, text) in enumerate(steps):
                ask("STEP %d/%d: %s" % (ri * 2 + si + 1, len(SP) * 2, text))
                arm(rd, True)
                t0, total, mine = time.time(), 0, 0
                while time.time() - t0 < 8 and total < 3000:
                    for ev in intr.wait(0.5):
                        total += 1
                        rr = rva(ev["rip"], base)
                        ri_ = regof.get(rr, -1)
                        who = "any"
                        if ri_ >= 0:
                            try:
                                task = ev["regs"][ri_]
                                who = "her" if struct.unpack("<Q", ps.read(pid, task + 0x10, 8))[0] == ped else "other"
                            except ProbeError:
                                who = "?"
                        k = ("r%d_%s" % (ri + 1, label), rr, who)
                        seen[k] = seen.get(k, 0) + 1
                        if who in ("her", "any"):
                            mine += 1
                            if seen[k] <= 2:
                                try:
                                    stk = [rva(a, base) for a in ps.stack(pid, ev["rbp"], ev["rsp"], 16)]
                                except ProbeError:
                                    stk = []
                                ent = {"phase": k[0], "rip": rr, "who": who, "stack": stk,
                                       "regs": dict(zip(REGN, ev["regs"]))}
                                if ri_ >= 0:
                                    try:
                                        ent["task280"] = ps.read(pid, ev["regs"][ri_] + 0x280, 0xD0).hex()
                                    except ProbeError:
                                        pass
                                report["hits"].append(ent)
                        try:
                            ps.go(0)
                        except ProbeError:
                            pass
                    sys.stdout.write("\r   %d stops, %d hers" % (total, mine))
                    sys.stdout.flush()
                arm(rd, False)
                release()
                print()
    finally:
        try:
            arm(SP[0], False)
        except ProbeError:
            pass
        release()
    report["counts"] = [{"phase": k[0], "rip": k[1], "who": k[2], "n": v} for k, v in seen.items()]
    print("\n   her counts per place (outside / inside):")
    for ri, rd in enumerate(SP):
        for r, _ in rd:
            o = sum(v for k, v in seen.items() if k[0] == "r%d_outside" % (ri + 1) and k[1] == r and k[2] in ("her", "any"))
            i_ = sum(v for k, v in seen.items() if k[0] == "r%d_inside" % (ri + 1) and k[1] == r and k[2] in ("her", "any"))
            print("     %x   %5d / %5d" % (r, o, i_))
    return report


AR_POINTS = [0x28611D2, 0x2861230]           # the two hand-offs into the clip-timer dispatcher 0x2861290 (rdi = timer object, rbx = aim task)


def find_animrate(ps, pid, base, intr):
    """snapshots of the clip-timer objects the aim action drives (rate at +0x3C, time +0x38) while the trigger is held,
    outside (fires) and inside the building (does not fire)"""
    report = {"tool": "vi_probe 40 animrate", "base": base, "snaps": {}}
    ped = struct.unpack("<Q", ps.read(pid, base + PED_PTR, 8))[0]

    def arm(on):
        for i, r in enumerate(AR_POINTS):
            ps.watch(i, 1 if on else 0, 0, 0, (base + r) if on else 0)

    def release():
        for _ in intr.wait(0.3):
            try:
                ps.go(0)
            except ProbeError:
                pass
    steps = [("outside", "OUTSIDE (fires): LMG drawn. Press Enter, then HOLD L2 and HOLD R2 until it says done (8 s)."),
             ("inside", "INSIDE the building (no fire): LMG drawn. Press Enter, then HOLD L2 and HOLD R2 until it "
              "says done (8 s).")]
    try:
        for label, text in steps:
            ask(text)
            snaps = []
            arm(True)
            t0 = time.time()
            while time.time() - t0 < 8:
                for ev in intr.wait(0.5):
                    rr = rva(ev["rip"], base)
                    obj, task = ev["regs"][8], ev["regs"][11]
                    try:
                        if len(snaps) < 40 and struct.unpack("<Q", ps.read(pid, task + 0x10, 8))[0] == ped:
                            ent = {"rip": rr, "obj": obj, "t": round(time.time() - t0, 2),
                                   "b": ps.read(pid, obj, 0x200).hex()}
                            sub = struct.unpack("<Q", ps.read(pid, obj + 0x68, 8))[0]
                            if is_heap(sub, base):
                                ent["sub68"] = ps.read(pid, sub, 0x40).hex()
                            snaps.append(ent)
                    except ProbeError:
                        pass
                    try:
                        ps.go(0)
                    except ProbeError:
                        pass
                sys.stdout.write("\r   %d snapshots" % len(snaps))
                sys.stdout.flush()
            arm(False)
            release()
            print()
            report["snaps"][label] = snaps
    finally:
        try:
            arm(False)
        except ProbeError:
            pass
        release()
    for label in ("outside", "inside"):
        print("   %s:" % label)
        for x in report["snaps"].get(label, [])[:6]:
            b = bytes.fromhex(x["b"])
            f = struct.unpack_from("<4f", b, 0x30)
            print("     %x obj %x  +30 %.3f +34 %.3f +38 %.3f +3c %.4f  state %d" % (x["rip"], x["obj"], f[0], f[1], f[2], f[3],
                                                                             struct.unpack_from("<i", b, 0xC4)[0]))
    return report


CC_RET = 0xD4EAEB                             # common return of the shot-cycle condition 0xD4E870 (r12b = answer, r14 = control object)


def find_cyclecond(ps, pid, base, intr):
    """the shot-cycle condition's inputs and answer for each clip move (from type -> to type), her only, with the
    trigger held, outside (fires) vs inside the building (does not)"""
    report = {"tool": "vi_probe 41 cyclecond", "base": base, "counts": [], "samples": []}
    ped = struct.unpack("<Q", ps.read(pid, base + PED_PTR, 8))[0]
    seen = {}

    def release():
        for _ in intr.wait(0.3):
            try:
                ps.go(0)
            except ProbeError:
                pass
    steps = [("outside", "OUTSIDE (fires): LMG drawn. Press Enter, then HOLD L2 and HOLD R2 until it says done (8 s)."),
             ("inside", "INSIDE the building (no fire): LMG drawn. Press Enter, then HOLD L2 and HOLD R2 until it "
              "says done (8 s).")]
    try:
        for label, text in steps:
            ask(text)
            ps.watch(0, 1, 0, 0, base + CC_RET)
            t0, total, mine = time.time(), 0, 0
            while time.time() - t0 < 8 and total < 4000:
                for ev in intr.wait(0.5):
                    total += 1
                    rg = ev["regs"]
                    try:
                        if struct.unpack("<Q", ps.read(pid, rg[1] + 8, 8))[0] == ped:
                            mine += 1
                            fr = struct.unpack("<Q", ps.read(pid, ev["rbp"] - 0x50, 8))[0]
                            to = struct.unpack("<Q", ps.read(pid, ev["rbp"] - 0x38, 8))[0]
                            ft = struct.unpack("<i", ps.read(pid, fr + 4, 4))[0] if is_heap(fr, base) else -1
                            tt = struct.unpack("<i", ps.read(pid, to + 4, 4))[0] if is_heap(to, base) else -1
                            loc = ps.read(pid, ev["rbp"] - 0x30, 8)
                            ctl = ps.read(pid, rg[1] + 0x20, 0x14)
                            k = (label, ft, tt, rg[3] & 1, rg[0] & 0xFF, rg[7] & 0xFF, rg[6] & 0xFF, rg[9] & 0xFF,
                                 loc[0], loc[6], ctl.hex())
                            seen[k] = seen.get(k, 0) + 1
                    except ProbeError:
                        pass
                    try:
                        ps.go(0)
                    except ProbeError:
                        pass
                sys.stdout.write("\r   %d stops, %d hers" % (total, mine))
                sys.stdout.flush()
            ps.watch(0, 0, 0, 0, 0)
            release()
            print()
    finally:
        try:
            ps.watch(0, 0, 0, 0, 0)
        except ProbeError:
            pass
        release()
    names = ["phase", "from", "to", "answer", "r15", "r8", "r9", "sil", "trig_le0", "ctl28", "ctl20"]
    report["counts"] = [dict(zip(names, k), n=v) for k, v in seen.items()]
    print("\n   phase    from->to answer r15 r8 r9 sil trig ctl28   n")
    for k, v in sorted(seen.items(), key=lambda x: (x[0][0], -x[1])):
        print("   %-8s %3d->%-3d %d  %02x %02x %02x %02x  %d  %02x  %d" % (k[0], k[1], k[2], k[3], k[4], k[5], k[6], k[7], k[8], k[9], v))
    return report


def main():
    if len(sys.argv) < 2:
        print(__doc__)
        sys.exit(1)
    ip = sys.argv[1]
    mode = sys.argv[2] if len(sys.argv) > 2 else "guided"
    print("Connecting to ps5debug-NG at %s:744..." % ip)
    try:
        ps = PS5(ip)
    except OSError as e:
        print("Could not connect: %s\nIs ps5debug-NG running on the PS5, and is the IP right?" % e)
        sys.exit(1)
    intr = None
    attached = False
    try:
        pid = find_game(ps)
        base = eboot_base(ps, pid)
        print("GTA VI pid %d, eboot base 0x%x" % (pid, base))
        if mode == "sforce":
            out = sforce_mode(ps, pid, base)
            with open("vi_probe_sforce.json", "w") as f:
                json.dump(out, f, separators=(",", ":"))
            print("\nSaved %s. Send this file to Claude." % os.path.abspath("vi_probe_sforce.json"))
            return
        if mode == "sglob":
            out = find_sglob(ps, pid, base)
            with open("vi_probe_sglob.json", "w") as f:
                json.dump(out, f, separators=(",", ":"))
            print("\nSaved %s. Send this file to Claude." % os.path.abspath("vi_probe_sglob.json"))
            return
        if mode == "wtable":
            out = find_wtable(ps, pid, base)
            with open("vi_probe_wtable.json", "w") as f:
                json.dump(out, f, separators=(",", ":"))
            print("\nSaved %s. Send this file to Claude." % os.path.abspath("vi_probe_wtable.json"))
            return
        if mode == "aiminput":
            out = find_aiminput(ps, pid, base)
            with open("vi_probe_aiminput.json", "w") as f:
                json.dump(out, f, separators=(",", ":"))
            print("\nSaved %s. Send this file to Claude." % os.path.abspath("vi_probe_aiminput.json"))
            return
        if mode == "aimforce":
            out = aimforce_mode(ps, pid, base)
            with open("vi_probe_aimforce.json", "w") as f:
                json.dump(out, f, separators=(",", ":"))
            print("\nSaved %s. Send this file to Claude." % os.path.abspath("vi_probe_aimforce.json"))
            return
        if mode == "force":
            out = force_mode(ps, pid, base)
            with open("vi_probe_force.json", "w") as f:
                json.dump(out, f, separators=(",", ":"))
            print("\nSaved %s. Send this file to Claude." % os.path.abspath("vi_probe_force.json"))
            return
        intr = Interrupts()
        ps.attach(pid)
        attached = True
        time.sleep(0.5)
        if mode == "slotwatch":
            out, fn = find_slotwatch(ps, pid, base, intr), "vi_probe_slotwatch.json"
        elif mode == "cyclecond":
            out, fn = find_cyclecond(ps, pid, base, intr), "vi_probe_cyclecond.json"
        elif mode == "animrate":
            out, fn = find_animrate(ps, pid, base, intr), "vi_probe_animrate.json"
        elif mode == "dispatch":
            out, fn = find_shootpath(ps, pid, base, intr, DP_ROUNDS, "vi_probe 39 dispatch"), "vi_probe_dispatch.json"
        elif mode == "shootpath":
            out, fn = find_shootpath(ps, pid, base, intr), "vi_probe_shootpath.json"
        elif mode == "firestate":
            out, fn = find_firestate(ps, pid, base, intr), "vi_probe_firestate.json"
        elif mode == "shotwatch":
            out, fn = find_shotwatch(ps, pid, base, intr), "vi_probe_shotwatch.json"
        elif mode == "doorwatch":
            out, fn = find_doorwatch(ps, pid, base, intr), "vi_probe_doorwatch.json"
        elif mode == "npcwatch":
            out, fn = find_npcwatch(ps, pid, base, intr), "vi_probe_npcwatch.json"
        elif mode == "defpath":
            out, fn = find_defpath(ps, pid, base, intr), "vi_probe_defpath.json"
        elif mode == "reticle":
            out, fn = find_reticle(ps, pid, base, intr), "vi_probe_reticle.json"
        elif mode == "aimpath":
            out, fn = find_aimpath(ps, pid, base, intr), "vi_probe_aimpath.json"
        elif mode == "framewatch2":
            out, fn = find_framewatch2(ps, pid, base, intr), "vi_probe_framewatch2.json"
        elif mode == "framewatch":
            out, fn = find_framewatch(ps, pid, base, intr), "vi_probe_framewatch.json"
        elif mode == "aimcam":
            out, fn = find_aimcam(ps, pid, base, intr), "vi_probe_aimcam.json"
        elif mode == "aimflag":
            out, fn = find_aimflag(ps, pid, base, intr), "vi_probe_aimflag.json"
        elif mode == "firewatch":
            out, fn = find_firewatch(ps, pid, base, intr), "vi_probe_firewatch.json"
        elif mode == "reqwatch":
            out, fn = find_reqwatch(ps, pid, base, intr), "vi_probe_reqwatch.json"
        elif mode == "holster":
            out, fn = find_holster(ps, pid, base, intr), "vi_probe_holster.json"
        elif mode == "equip":
            out, fn = find_equip(ps, pid, base, intr), "vi_probe_equip.json"
        elif mode == "gzone":
            out, fn = find_gzone(ps, pid, base, intr), "vi_probe_gzone.json"
        elif mode == "rules":
            out, fn = find_rules(ps, pid, base, intr), "vi_probe_rules.json"
        elif mode == "zone":
            out, fn = find_zone(ps, pid, base, intr), "vi_probe_zone.json"
        elif mode == "weapon":
            out, fn = find_weapon(ps, pid, base, intr), "vi_probe_weapon.json"
        elif mode == "exec":
            targets = parse_targets(sys.argv[3:])
            if not targets:
                raise ProbeError("give the addresses after 'exec', e.g.  exec w:adb71ac")
            out, fn = exec_mode(ps, pid, base, targets, intr), "vi_probe_exec.json"
        elif mode == "aimdiff":
            out, fn = find_aimdiff(ps, pid, base, intr), "vi_probe_aimdiff.json"
        elif mode == "aimsample":
            out, fn = aim_sample(ps, pid, base, ip), "vi_probe_aimsample.json"
        else:
            out, fn = guided(ps, pid, base, ip), "vi_probe_report.json"
        with open(fn, "w") as f:
            json.dump(out, f, separators=(",", ":"))
        print("\nSaved %s (%d KB). Send this file to Claude." % (os.path.abspath(fn), os.path.getsize(fn) // 1024))
    except ProbeError as e:
        print("\nStopped: %s" % e)
    except KeyboardInterrupt:
        print("\nCancelled.")
    finally:
        if attached:
            try:
                ps.go(0)
            except Exception:
                pass
            try:
                ps.detach()
                print("Detached from the game.")
            except Exception:
                print("Could not detach cleanly: if the game stays frozen, close it from the PS menu.")
        if intr:
            intr.close()


if __name__ == "__main__":
    main()
