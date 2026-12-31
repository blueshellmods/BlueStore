# Makes BlueStore's sound effects and music loop. Edit and run again to change them.
import math, struct, wave, os
RATE = 22050
OUT = os.path.join(os.path.dirname(__file__), '..', 'resin', 'res')

def hz(note):
    return 440 * 2 ** ((note - 69) / 12)

def add(buf, start, note, length, vol, attack=0.005, decay=4.0, bright=0.25):
    f = hz(note)
    for i in range(int(length * RATE)):
        t = i / RATE
        env = min(1, t / attack) * math.exp(-decay * t) * min(1, (length - t) / 0.03)
        s = math.sin(2 * math.pi * f * t) + bright * math.sin(4 * math.pi * f * t)
        buf[(int(start * RATE) + i) % len(buf)] += s * env * vol  # tails wrap, so loops are seamless

def save(name, buf):
    with wave.open(os.path.join(OUT, name + '.wav'), 'wb') as w:
        w.setnchannels(1); w.setsampwidth(2); w.setframerate(RATE)
        w.writeframes(b''.join(struct.pack('<h', int(max(-1, min(1, s)) * 32767)) for s in buf))

def sfx(name, seconds, notes):
    buf = [0.0] * int(seconds * RATE)
    for start, note, length, vol, decay in notes:
        add(buf, start, note, length, vol, decay=decay)
    save('sfx_' + name, buf)

sfx('move', 0.09, [(0, 88, 0.08, 0.18, 45)])
sfx('select', 0.25, [(0, 76, 0.12, 0.3, 20), (0.06, 83, 0.18, 0.3, 16)])
sfx('back', 0.22, [(0, 79, 0.1, 0.25, 22), (0.06, 72, 0.15, 0.25, 18)])
sfx('tab', 0.14, [(0, 81, 0.13, 0.22, 28)])
sfx('done', 0.8, [(0, 72, 0.3, 0.25, 7), (0.1, 76, 0.3, 0.25, 7), (0.2, 79, 0.3, 0.25, 7), (0.3, 84, 0.5, 0.3, 5)])
sfx('error', 0.4, [(0, 55, 0.18, 0.35, 10), (0.16, 52, 0.22, 0.35, 10)])

# calm loop: eight bars at 84 bpm, soft chords, bass and a bell melody
beat = 60 / 84
music = [0.0] * int(32 * beat * RATE)
chords = [(48, [64, 67, 71]), (45, [64, 67, 72]), (41, [64, 69, 72]), (43, [62, 67, 71])] * 2
tune = [[76, 79, 83, 79], [76, 81, 84, 81], [77, 81, 84, 88], [79, 83, 86, 83]]
for bar, (bass, chord) in enumerate(chords):
    at = bar * 4 * beat
    for n in chord:
        add(music, at, n, 4.4 * beat, 0.045, attack=0.35, decay=0.35, bright=0.1)
    for b in (0, 2):
        add(music, at + b * beat, bass, 1.8 * beat, 0.13, attack=0.02, decay=1.5, bright=0.1)
    for i, n in enumerate(tune[bar % 4]):
        if bar < 4 or i % 2 == 0:
            add(music, at + (i + 0.5 * (i % 2)) * beat, n, 1.6 * beat, 0.07, decay=3.0)
save('music', music)
