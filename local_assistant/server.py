"""Drishti local lab-assistant server (runs on the laptop).

Audio in (WAV from ESP32) -> Gemini -> Marathi/English TTS -> PCM16 16 kHz mono out.

Run:  python server.py
Key:  GEMINI_API_KEY env var, or api_key.txt next to this file.
"""
import asyncio
import array
import io
import json
import os
import socket
import struct
import sys
import threading
import time
import wave

import edge_tts
import miniaudio

try:
    sys.stdout.reconfigure(encoding="utf-8", errors="replace")
    sys.stderr.reconfigure(encoding="utf-8", errors="replace")
except Exception:
    pass

PORT = int(os.getenv("PORT", "5000"))
DISCOVERY_PORT = int(os.getenv("DISCOVERY_PORT", "5001"))
HERE = os.path.dirname(os.path.abspath(__file__))


def ts():
    return time.strftime("%H:%M:%S")

PROMPT = (
    "You are Drishti, a friendly voice assistant in an electronics and computer lab. "
    "The audio may be noisy. Identify the question the speaker asks (Marathi, Hindi or English) "
    "and ANSWER it directly in the same language, in at most 2 short sentences. "
    "Never repeat or rephrase the question; always give the actual answer or fact. "
    "Write speech in the native script of that language: Devanagari for Marathi and Hindi, "
    "Latin for English. "
    'Reply with JSON only: {"heard": "<question the speaker asked, in Latin letters, max 40 chars>", '
    '"speech": "<answer>", "lang": "<mr or hi or en>", '
    '"screen": "<very short English summary in ASCII, max 60 characters>"}'
)

VOICES = {
    "mr": "mr-IN-AarohiNeural",
    "hi": "hi-IN-SwaraNeural",
    "en": "en-IN-NeerjaNeural",
}

CANDIDATES = [
    "gemini-3.1-flash-lite",
    "gemini-3.5-flash-lite",
    "gemini-3.6-flash",
    "gemini-3.8-flash",
]

_client = None
_model = None
history = []   # last few (heard, answer) turns for follow-up questions
MAX_TURNS = 3


def api_key():
    key = os.getenv("GEMINI_API_KEY", "").strip()
    if not key:
        path = os.path.join(HERE, "api_key.txt")
        if os.path.exists(path):
            key = open(path, encoding="utf-8").read().strip()
    return key


def get_client():
    global _client
    if _client is None:
        from google import genai
        from google.genai import types
        key = api_key()
        if not key:
            raise RuntimeError("GEMINI_API_KEY not set and api_key.txt missing")
        _client = genai.Client(api_key=key,
                               http_options=types.HttpOptions(timeout=15000))
    return _client


def pick_model():
    global _model
    if _model:
        return _model
    forced = os.getenv("GEMINI_MODEL", "").strip()
    if forced:
        _model = forced
        return _model
    try:
        names = [m.name.split("/")[-1] for m in get_client().models.list()]
    except Exception as e:
        print("Model list failed:", e)
        _model = CANDIDATES[0]
        return _model
    for n in CANDIDATES:
        if n in names:
            _model = n
            return _model
    for n in names:
        if "flash" in n and "image" not in n and "audio" not in n and "live" not in n:
            _model = n
            return _model
    _model = names[0] if names else CANDIDATES[0]
    return _model


def model_order():
    forced = os.getenv("GEMINI_MODEL", "").strip()
    if forced:
        return [forced]
    first = pick_model()
    return [first] + [m for m in CANDIDATES if m != first]


def to_wav(pcm):
    buf = io.BytesIO()
    with wave.open(buf, "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(16000)
        w.writeframes(pcm)
    return buf.getvalue()


def _norm(s):
    return "".join(c for c in s.lower() if c.isalnum())


def ask(pcm):
    global _model
    from google.genai import types
    wav = to_wav(pcm)
    prompt = PROMPT
    if history:
        ctx = "\n".join(f"User: {h}\nDrishti: {a}" for h, a in history[-MAX_TURNS:])
        prompt += (
            "\n\nRecent conversation (context only, for follow-up questions):\n" + ctx +
            "\n\nIMPORTANT: The NEW audio is always the current question. If the new audio is a "
            "greeting, a new topic, or unrelated to the conversation, ignore the conversation "
            "completely. Never copy the previous question. Transcribe 'heard' strictly from the NEW audio."
        )
    last = None
    deadline = time.time() + 28
    for model in model_order():
        if time.time() > deadline:
            print(ts(), "Deadline reached")
            break
        try:
            resp = get_client().models.generate_content(
                model=model,
                contents=[
                    types.Part.from_bytes(data=wav, mime_type="audio/wav"),
                    types.Part.from_text(text=prompt),
                ],
            )
            text = resp.text or ""
            data = json.loads(text[text.find("{"): text.rfind("}") + 1])
            speech = str(data.get("speech", "")).strip()
            screen = str(data.get("screen", "")).strip()
            lang = str(data.get("lang", "")).strip().lower()[:2]
            heard = str(data.get("heard", "")).strip()
            print(ts(), "Heard:", heard)
            if not speech or _norm(speech) == _norm(heard):
                print("Model", model, "echoed the question, trying next")
                last = RuntimeError("echoed question")
                continue
            if heard:
                history.append((heard, speech))
                del history[:-MAX_TURNS]
            _model = model
            return heard, speech, screen, lang
        except Exception as e:
            last = e
            print("Model", model, "failed:", str(e)[:80])
    raise last


def voice_for(text, lang=""):
    devanagari = any("\u0900" <= c <= "\u097f" for c in text)
    if lang in ("mr", "hi"):
        if devanagari:
            return VOICES[lang]
    elif lang == "en" and not devanagari:
        return VOICES["en"]
    if devanagari:
        return VOICES["mr"]
    return VOICES["en"]


async def _tts(text, voice):
    out = bytearray()
    async for chunk in edge_tts.Communicate(text, voice).stream():
        if chunk["type"] == "audio":
            out += chunk["data"]
    return bytes(out)


async def _tts_limited(text, voice):
    return await asyncio.wait_for(_tts(text, voice), timeout=10)


def speak(text, lang=""):
    voice = voice_for(text, lang)
    mp3 = b""
    for attempt in range(2):
        try:
            mp3 = asyncio.run(_tts_limited(text, voice))
            if mp3:
                break
        except Exception as e:
            print(ts(), "TTS failed:", str(e)[:80])
    if not mp3:
        return b""
    audio = miniaudio.decode(mp3,
                             output_format=miniaudio.SampleFormat.SIGNED16,
                             nchannels=1, sample_rate=16000)
    samples = audio.samples
    if len(samples):
        peak = max(max(samples), -min(samples))
        if peak > 0:
            gain = 27000.0 / peak
            samples = array.array("h", (int(s * gain) for s in samples))
    return samples.tobytes()


def recv_exact(stream, n):
    buf = bytearray()
    while len(buf) < n:
        chunk = stream.read(n - len(buf))
        if not chunk:
            raise ConnectionError("client closed")
        buf += chunk
    return bytes(buf)


def ascii_line(s, limit):
    return s.encode("ascii", "ignore").replace(b"\n", b" ").replace(b"\r", b" ")[:limit].strip()


def send_headers(conn, heard, screen):
    h = ascii_line(heard, 40) or b"-"
    c = ascii_line(screen, 60)
    conn.sendall(h + b"\n" + c + b"\n")


def handle(conn):
    stream = conn.makefile("rb")
    pcm = bytearray()
    while True:
        head = stream.read(2)
        if len(head) < 2:
            return
        size = struct.unpack("<H", head)[0]
        if size == 0:
            break
        pcm += recv_exact(stream, size)

    print(ts(), f"Audio: {len(pcm) / 32000:.1f} sec")
    try:
        with open(os.path.join(HERE, "last_audio.wav"), "wb") as f:
            f.write(to_wav(bytes(pcm)))
    except Exception:
        pass
    try:
        if len(pcm) < 8000:
            heard, speech, screen, lang = "", "Please hold the button and speak.", "Hold button and speak", "en"
        else:
            heard, speech, screen, lang = ask(pcm)
        print(ts(), "Answer:", speech, "| lang:", lang or "-", "| voice:", voice_for(speech, lang))
        send_headers(conn, heard, screen)
        reply = speak(speech, lang)
        print(ts(), "Reply bytes:", len(reply))
        try:
            with open(os.path.join(HERE, "last_reply.wav"), "wb") as f:
                f.write(to_wav(reply))
        except Exception:
            pass
    except Exception as e:
        print("ERROR:", repr(e))
        try:
            send_headers(conn, "", "Error - check laptop")
        except OSError:
            return
        reply = b""

    conn.sendall(struct.pack("<I", len(reply)) + reply)
    print(ts(), "Sent reply")


def local_ip():
    s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    try:
        s.connect(("8.8.8.8", 80))
        return s.getsockname()[0]
    finally:
        s.close()


def discovery_loop():
    s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    s.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    s.bind(("0.0.0.0", DISCOVERY_PORT))
    while True:
        try:
            data, addr = s.recvfrom(256)
        except OSError:
            continue
        if data.startswith(b"DRISHTI?"):
            try:
                s.sendto(b"DRISHTI " + local_ip().encode(), addr)
                print(ts(), "Discovery reply to", addr[0])
            except OSError:
                pass


def serve(conn, addr):
    print(ts(), "Connection from", addr[0])
    with conn:
        conn.settimeout(30)
        try:
            handle(conn)
        except OSError as e:
            print(ts(), "Connection error:", e)


if __name__ == "__main__":
    print("Laptop:", socket.gethostname(), "IP:", local_ip(), "PORT:", PORT)
    if not api_key():
        print("WARNING: GEMINI_API_KEY not set and api_key.txt not found")
    else:
        try:
            print("Gemini model:", pick_model())
        except Exception as e:
            print("Model check failed:", e)
    threading.Thread(target=discovery_loop, daemon=True).start()
    print("Discovery UDP port:", DISCOVERY_PORT)
    with socket.create_server(("0.0.0.0", PORT)) as server:
        print("Server ready. ESP32 should connect to", local_ip(), "port", PORT)
        while True:
            conn, addr = server.accept()
            threading.Thread(target=serve, args=(conn, addr), daemon=True).start()
