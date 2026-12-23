"""Convert the supplied Flash MP3s to signed, aligned 16 kHz SGDK PCM4 samples."""
from pathlib import Path
import os
import subprocess
import tempfile
import numpy as np

root = Path(__file__).resolve().parents[1]
sounds = root.parent / "analysis/sound"
out = root / "res/pcm"
out.mkdir(exist_ok=True)

decoder = os.environ.get("RK2_DECODER", root.parent / ".local" / ("decode.exe" if os.name == "nt" else "decode"))

def sample(name, asset, peak, limit=None):
    file = next(sounds.glob(str(asset)+"_*.mp3"))
    with tempfile.TemporaryDirectory() as tmp:
        raw = Path(tmp)/"audio.raw"
        info = subprocess.check_output([decoder, file, raw])
        hz, channels, count = map(int, info.split())
        x = np.fromfile(raw,"<i2").reshape(-1,channels).mean(axis=1)
    x -= x.mean()
    if name=="drone":
        # Remove quiet loop padding to leave room for spawn cues in 2 MiB.
        x=x[:-int(.66*hz)]
    if limit:
        start = max(0,int(np.argmax(abs(x)>0.05*abs(x).max()))-hz//250)
        x = x[start:start+int(hz*limit)]
    t = np.arange(-36,37)
    kernel = np.sinc(t*14500/hz)*np.hamming(len(t))
    x = np.convolve(x,kernel/kernel.sum(),mode="same")
    x = np.interp(np.arange(0,len(x),hz/16000),np.arange(len(x)),x)
    x *= peak/np.percentile(abs(x),99.95)
    x = x.clip(-peak,peak)
    x[:32] *= np.linspace(0,1,32)
    x[-512:] *= np.linspace(1,0,512)
    if name.startswith("die_"):
        # Share the impact channel with the explosion, leaving the other
        # three voices for music/ambience, gunfire and pickup feedback.
        blast=np.fromfile(out/"blast.pcm",dtype="i1")
        n=min(len(x),len(blast))
        x[:n]+=blast[:n]*np.linspace(.43,0,n)
        x=x.clip(-125,125)
    x = np.pad(x,(0,-len(x)%256))
    x.round().astype("i1").tofile(out/(name+".pcm"))
    print(name,len(x))

sample("score",49,82)
sample("drone",47,82)
sample("blast",85,96,1.15)
sample("shot",9,62,.27)
sample("pickup",40,64,.28)
sample("level",62,64,1.8)
sample("impact",109,56,.20)
sample("hurt",57,80,.35)

sample("die_small",128,94,.55)
sample("die_medium",37,100,.85)
sample("die_big",60,104,1.16)
sample("die_nest",88,100,.93)
sample("die_trooper",33,94,.72)

sample("panel",118,75,.55)
# Drop the pitch of a metal strike as the drum recedes below the deck.
t=np.arange(7168)/16000
strike=np.fromfile(out/"impact.pcm",dtype="i1")
ring=np.sin(2*np.pi*(780*t-710*t*t))+.32*np.sin(2*np.pi*(1680*t-1550*t*t))
fall=ring*38*np.minimum(1,t*90)*(1-t/t[-1])**1.3
fall[:len(strike)]+=strike*.8
fall.round().astype("i1").tofile(out/"barrel_fall.pcm")

# Door, trap and wall impacts use the corresponding PC samples.
sample("door",98,75,.45)
sample("trap",96,90,.85)
for n,asset in enumerate((114,129,70)):
    sample("wall"+str(n),asset,55,.17)
sample("close",34,70,.43)

sample("portal",102,72,.35)
sample("hatch",81,48,.16)
