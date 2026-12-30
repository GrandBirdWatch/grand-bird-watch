"""Embed credited field recordings and keep song order aligned with the clips."""
import argparse
import hashlib
from pathlib import Path
import shutil
import struct
import wave
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from flock import BLACKBIRD_SONGS, BLACKBIRD_ALARMS

RECORDINGS = (
    ("blackbird", "XC1180530", "45427a7bf48bd0d7e81adf2304aba10283e391f50ccdd8324aee09a62781e75d"),
    ("kunming", "XC1172794", "9e55aae8ecafc37ca7236a0fc0eb7d43f99fbe67e9f9ab904004d9f6afb80156"),
    ("songjiang", "XC1174967", "cdcb88365036bd470881ea3152d5ff419cec4c224cbfec3c3394fb263d60ede2"),
    ("minhang", "XC1104727", "3afff0af379f0e29599c781920e06a0a43387486c0e71449b575cd140dab963a"),
    ("alarm", "XC1136970", "38158669b3b6cad446c400c21ef924b61370d1563775825c66871b37671e302e"),
    ("alarmB", "XC1136970-b", "62d562fbceb8167730224258b1186c4fc10e69268ea316a55085fed2ae0d171c"),
    ("alarmC", "XC1136970-c", "70f4ea48c1d9f0bdb9b27442708a64084c3fb81a3bcfc27fb4da8ee980d25fdb"),
    ("nightjar", "XC815589", "211c776444c53fccdbfa0f091c1699e1781e65b99234f8a27ee28707607d66d3"),
    ("call", "XC476785", "986e15f1c3329b719c603fac1da8c3a56aab9b9569c47cf773e4d65d9dc8af15"),
    ("sing", "XC758306", "bd449bb79dd7ed2ab9bca3f2942b106f77cc8102dfc18aac0d5da0554f467d59"),
)


def read_clip(name, digest, dest):
    audio = Path(__file__).resolve().parents[2] / "assets/audio"
    clip, = audio.glob(f"*/{name}.wav")
    if hashlib.sha256(clip.read_bytes()).hexdigest() != digest:
        raise ValueError(f"Expected the documented {name} excerpt")
    with wave.open(str(clip), "rb") as wav:
        if (wav.getnchannels(), wav.getsampwidth(), wav.getframerate()) != (1, 2, 48000):
            raise ValueError("Expected 48 kHz mono PCM16")
        pcm = struct.unpack(f"<{wav.getnframes()}h", wav.readframes(wav.getnframes()))
    # manage.py and the launcher keep the credits together under assets/audio.
    credit = clip.with_name(name.split("-")[0] + ".md")
    if digest not in credit.read_text("utf-8"):
        raise ValueError(f"Missing recording credit for {name}")
    shutil.copyfile(clip, dest)
    return pcm


def flight_burst(pcm):
    """Re-cut the two real XC476785 whistles at their recorded pitch."""
    burst = []
    ends = []
    for start, gap, gain in [(145, 0, 1.60), (1572, 35, 1.0), (145, 20, 1.75), (1572, 35, .92)]:
        burst.extend([0] * (gap * 48))
        note = pcm[start * 48:(start + 250) * 48]
        for i, sample in enumerate(note):
            fade = min(i, len(note)-1-i, 8*48) / (8*48)
            burst.append(round(sample * gain * fade))
        ends.append(len(burst))
    return burst, ends


def generate(inc, preview):
    inc.parent.mkdir(parents=True, exist_ok=True)
    preview.parent.mkdir(parents=True, exist_ok=True)
    with inc.open("w", encoding="ascii") as out:
        out.write("constexpr unsigned callRate = 48000;\n")
        for role, name, digest in RECORDINGS:
            dest = preview.with_name({
                "call": preview.name, "sing": "kingfisher-sing.wav", "nightjar": "nightjar-call.wav",
                "blackbird": "blackbird-song.wav", "alarm": "blackbird-alarm.wav",
                "kunming": "blackbird-song-kunming.wav", "songjiang": "blackbird-song-songjiang.wav",
                "minhang": "blackbird-song-minhang.wav", "alarmB": "blackbird-alarm-b.wav",
                "alarmC": "blackbird-alarm-c.wav",
            }[role])
            pcm = read_clip(name, digest, dest)
            if role == "call":
                pcm, ends = flight_burst(pcm)
                out.write("constexpr unsigned callEnds[] = {" + ",".join(map(str, ends)) + "};\n")
                with wave.open(str(dest), "wb") as wav:
                    wav.setparams((1, 2, 48000, 0, "NONE", ""))
                    wav.writeframes(struct.pack(f"<{ends[2]}h", *pcm[:ends[2]]))
            out.write(f"constexpr int16_t {role}Pcm[] = {{\n")
            for i in range(0, len(pcm), 24):
                out.write("    " + ",".join(map(str, pcm[i:i+24])) + ",\n")
            out.write("};\n")
        roles = {name: role for role, name, _ in RECORDINGS}
        for label, names in (("songTakes", BLACKBIRD_SONGS), ("alarmTakes", BLACKBIRD_ALARMS)):
            out.write(f"constexpr Recording {label}[] = {{\n")
            for name in names:
                pcm = roles[name] + 'Pcm'
                out.write(f'    {{{pcm}, sizeof({pcm}), "{name}"}},\n')
            out.write("};\n")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--inc", type=Path, required=True)
    parser.add_argument("--preview", type=Path, required=True)
    args = parser.parse_args()
    generate(args.inc, args.preview)
