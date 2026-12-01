"""Build the UE playback table from two SDT TAEs, exported parameter CSVs and imported clips."""
import argparse
import csv
from pathlib import Path
import struct


ROOT = Path(__file__).resolve().parents[2]
OUTPUT = ROOT / "Source/SekiroBattle/Private/GenichiroMoveTable.inl"


def read_tae(path):
    data = path.read_bytes()
    if data[:4] != b"TAE " or data[4] != 0 or data[7] != 255 or struct.unpack_from("<II", data, 8) != (0x1000D, len(data)):
        raise ValueError(f"Expected uncompressed little-endian SDT TAE: {path}")
    count, table = struct.unpack_from("<iQ", data, 84)
    animations = {}
    for i in range(count):
        animation, body = struct.unpack_from("<QQ", data, table + i * 16)
        headers, _, _, mini, event_count = struct.unpack_from("<QQQQI", data, body)
        kind, fields = struct.unpack_from("<QQ", data, mini)
        clip = event_source = animation
        if fields:
            if kind == 1:  # ImportOtherAnim borrows motion AND timed events.
                clip = event_source = struct.unpack_from("<i", data, fields + 8)[0]
            elif kind == 0:  # Standard may borrow HKX while retaining its own events.
                if data[fields + 9]:
                    clip = struct.unpack_from("<i", data, fields + 12)[0]
            else:
                raise ValueError(f"Unexpected TAE mini-header {kind} on {animation}")
        hits = set()
        for n in range(event_count):
            start_ptr, end_ptr, event = struct.unpack_from("<QQQ", data, headers + 24 * n)
            event_type = struct.unpack_from("<I", data, event)[0]
            if event_type not in (0, 1, 2):
                continue
            start = struct.unpack_from("<f", data, start_ptr)[0]
            end = struct.unpack_from("<f", data, end_ptr)[0]
            params = struct.unpack_from("<Q", data, event + 8)[0]
            if event_type == 0:
                jump = struct.unpack_from("<i", data, params)[0]
                if jump in (23, 78, 79, 86):
                    hits.add((start, end, jump, None))
            elif event_type == 1:
                judge = struct.unpack_from("<i", data, params + 8)[0]
                if judge >= 0:
                    hits.add((start, end, 1, judge))
            else:
                judge = struct.unpack_from("<i", data, params + 8)[0]
                if 500 <= judge < 600:  # Bow bullets. 6xx is SFX and 98x is a peril indicator.
                    hits.add((start, start, 2, judge))
                elif 980 <= judge < 990:
                    hits.add((start, start, 3, None))
        animations[animation] = clip, event_source, sorted(hits)
    return animations


def resolve(animations, animation, field):
    current = animation
    seen = set()
    while current in animations and animations[current][field] != current:
        if current in seen:
            raise ValueError(f"Cyclic animation reference at {current}")
        seen.add(current)
        current = animations[current][field]
    return current


def read_params(folder, name):
    with (folder / (name + ".csv")).open(encoding="utf-8-sig", newline="") as source:
        return {int(row["id"]): row for row in csv.DictReader(source)}


class AttackParams:
    def __init__(self, folder):
        self.attacks = read_params(folder, "AtkParam_Npc")
        self.bullets = read_params(folder, "Bullet")
        self.npcs = read_params(folder, "NpcParam")
        self.behaviors = {(int(r["variationId"]), int(r["behaviorJudgeId"]), int(r["refType"])): int(r["refId"])
                          for r in read_params(folder, "BehaviorParam").values()}

    def attack_type(self, variation, kind, judge):
        if judge is None:
            return "Slash"  # Unused for transition gates.
        ref = self.behaviors[variation, judge, kind - 1]
        if kind == 2:
            ref = int(self.bullets[ref]["atkId_Bullet"])
        atk = self.attacks[ref]
        if int(atk["atkThun"]) > 0:
            return "Lightning"
        if kind == 2:
            return "Arrow"
        if ref in (71000940, 71100940):
            return "MikiriProbe"  # 見切られダミー, zero damage.
        if ref in (71000170, 71100170) and (atk["throwFlag"], atk["throwTypeId"]) == ("1", "1"):
            # ラリアット首掴み引き寄せ (neck grab). The two rows differ against ordinary sword guard.
            defense = (atk["disableGuard_vsGuardAttribute0"], atk["disableJustGuard_vsGuardAttribute0"])
            return {("0", "0"): "GuardableGrab", ("1", "1"): "Grab"}[defense]
        if atk["atkAttribute"] == "3" and atk["disableGuard_vsGuardAttribute0"] == "1":
            return "Thrust"
        if ref in (71000140, 71000293, 71000341, 71100140, 71100293, 71100341):
            return "Sweep"  # The three named low cuts (下段) in each variant.
        return "Slash"


def emit(path, character, params):
    animations = read_tae(path)
    npc = {"c7100": 71001000, "c7110": 71100000}[character]
    variation = int(params.npcs[npc]["behaviorVariationId"])
    assets = ROOT / "Content/Sekiro/Genichiro/Animations" / character
    clips = {int(p.stem.split("_")[-1]) for p in assets.glob(f"A_{character}_a000_*.uasset")}
    if not clips:
        raise ValueError(f"No imported animations at {assets}")
    rows, hits = [], []
    for animation in sorted(animations):
        if not (3000 <= animation < 4000 or 5200 <= animation < 5300 or 8000 <= animation < 8800):
            continue
        clip = resolve(animations, animation, 0)
        if clip not in clips:
            continue
        event_source = resolve(animations, animation, 1)
        windows = {}
        for start, end, kind, judge in animations[event_source][2]:
            attack = params.attack_type(variation, kind, judge)
            key = (start, end, kind)
            if key in windows and attack != windows[key]:
                # A coextensive Mikiri sensor is covered by the real thrust.
                if {attack, windows[key]} != {"Thrust", "MikiriProbe"}:
                    raise ValueError(f"Ambiguous attack types for {character}/{animation}: {key}")
                attack = "Thrust"
            windows[key] = attack
        events = sorted(windows.items())
        if "MikiriProbe" in windows.values():
            raise ValueError(f"Unpaired Mikiri sensor in {character}/{animation}; needs its own collision handling")
        rows.append(f"    {{{animation}, {clip}, {event_source}, {len(hits)}, {len(events)}}},")
        for (start, end, kind), attack in events:
            attack_field = f", EBattleAttack::{attack}" if attack != "Slash" else ""
            hits.append(f"    {{{start:.7f}f, {end:.7f}f, {kind}{attack_field}}},")
    symbol = character.upper()
    return [f"constexpr FTaeMove {symbol}Moves[] = {{", *rows, "};",
            f"constexpr FTaeInterval {symbol}Events[] = {{", *hits, "};"]


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("c7100", type=Path)
    parser.add_argument("c7110", type=Path)
    parser.add_argument("param_export", type=Path, help="Folder with BehaviorParam, AtkParam_Npc, Bullet and NpcParam CSVs")
    parser.add_argument("--check", action="store_true", help="Compare the source data with the checked-in playback table")
    args = parser.parse_args()
    params = AttackParams(args.param_export)
    lines = ["// Generated by Scripts/Battle/build_genichiro_move_table.py from SDT TAE and game parameters."]
    for character in ("c7100", "c7110"):
        lines.extend(emit(getattr(args, character), character, params))
    rendered = "\n".join(lines) + "\n"
    if args.check:
        if OUTPUT.read_text(encoding="utf-8") != rendered:
            raise SystemExit(f"Stale table: regenerate {OUTPUT.name} from these sources")
        print("Both castle playback tables match the original TAE and attack parameters.")
    else:
        OUTPUT.write_text(rendered, encoding="utf-8", newline="\n")
