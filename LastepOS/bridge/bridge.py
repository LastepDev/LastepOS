#!/usr/bin/env python3
"""Мост LastepOS <-> настоящий ИИ.

VirtualBox: Настройки ВМ -> Последовательные порты -> Порт 1: включить, COM1,
режим «TCP», адрес 127.0.0.1:4555, галочка «Подключиться к существующему
каналу/сокету» ВКЛЮЧЕНА. Затем запустите этот скрипт ДО старта ВМ.

Ключи (через переменные окружения):
  DEEPSEEK_API_KEY / OPENROUTER_API_KEY / GROQ_API_KEY / MISTRAL_API_KEY / OPENAI_API_KEY (OpenAI-совместимые)
  OLLAMA_MODEL       -> локальная модель через Ollama (например qwen2.5:3b), без интернета и ключей
  MODEL              -> необязательно: имя модели вместо стандартной
  ANTHROPIC_API_KEY  -> Claude   (модель claude-haiku-5-5)
Без ключа: python3 bridge.py --mock  (просто эхо, для проверки связи).
"""
import argparse, json, os, socket, sys, urllib.error, urllib.request

SYSTEM = ("Ты Lastep AI, помощник, встроенный в хобби-операционную систему LastepOS "
          "(x86, свой загрузчик и ядро на C, 21 приложение, игры Craft 3D и Лабиринт 3D). "
          "Отвечай по-русски, дружелюбно и кратко: не больше 300 символов, без markdown и списков.")
MAXB = 380            # максимум байт ответа (лимит окна чата)
history = []


def post(url, headers, payload, timeout=40):
    headers = dict(headers, **{"User-Agent": "Mozilla/5.0 (Windows NT 10.0; Win64; x64) LastepBridge/1.0", "Accept": "application/json"})
    req = urllib.request.Request(url, json.dumps(payload).encode(), headers, method="POST")
    try:
        with urllib.request.urlopen(req, timeout=timeout) as r:
            return json.load(r)
    except urllib.error.HTTPError as e:
        body = e.read().decode("utf-8", "replace")[:200].replace("\n", " ")
        print("Ответ сервера:", e.code, body)
        raise Exception("HTTP %d %s" % (e.code, body[:80]))


def ask(mock):
    if mock:
        return "Мост работает. Вы написали: " + history[-1]["content"]
    if os.environ.get("OLLAMA_MODEL"):      # локальная модель на этом же компьютере (Ollama), без интернета и ключей
        url = os.environ.get("OLLAMA_URL", "http://127.0.0.1:11434/v1/chat/completions")
        d = post(url, {"Content-Type": "application/json"},
                 {"model": os.environ["OLLAMA_MODEL"], "max_tokens": 250, "stream": False,
                  "messages": [{"role": "system", "content": SYSTEM}] + history}, timeout=180)
        return d["choices"][0]["message"]["content"]
    presets = [("DEEPSEEK_API_KEY", "https://api.deepseek.com/chat/completions", "deepseek-chat"),
               ("OPENROUTER_API_KEY", "https://openrouter.ai/api/v1/chat/completions", "meta-llama/llama-3.3-70b-instruct:free"),
               ("GROQ_API_KEY", "https://api.groq.com/openai/v1/chat/completions", "llama-3.3-70b-versatile"),
               ("MISTRAL_API_KEY", "https://api.mistral.ai/v1/chat/completions", "mistral-small-latest"),
               ("OPENAI_API_KEY", os.environ.get("OPENAI_BASE_URL", "https://api.openai.com/v1").rstrip("/") + "/chat/completions", "gpt-4o-mini")]
    for env, url, model in presets:
        if os.environ.get(env):
            d = post(url, {"Content-Type": "application/json", "Authorization": "Bearer " + os.environ[env]},
                     {"model": os.environ.get("MODEL", model), "max_tokens": 250,
                      "messages": [{"role": "system", "content": SYSTEM}] + history})
            return d["choices"][0]["message"]["content"]
    if os.environ.get("ANTHROPIC_API_KEY"):
        d = post("https://api.anthropic.com/v1/messages",
                 {"Content-Type": "application/json", "x-api-key": os.environ["ANTHROPIC_API_KEY"],
                  "anthropic-version": "2023-06-01"},
                 {"model": os.environ.get("MODEL", "claude-haiku-5-5"), "max_tokens": 300,
                  "system": SYSTEM, "messages": history})
        return d["content"][0]["text"]
    return "На компьютере не задан ключ API (DEEPSEEK_API_KEY, OPENROUTER_API_KEY, GROQ_API_KEY ...)."


def clip(text):
    b = text.replace("\r", "").strip().encode()
    if len(b) > MAXB:
        b = b[:MAXB]
        while b and (b[-1] & 0xC0) == 0x80:   # не рвём UTF-8
            b = b[:-1]
        if b and b[-1] >= 0xC0:
            b = b[:-1]
        b = b.rstrip() + "…".encode()
        if len(b) > MAXB + 3:
            b = b[:MAXB]
    return b


def send_reply(conn, text):
    data = clip(text) + b"\x04"
    for i in range(0, len(data), 8):          # по 8 байт, ждём «+» от ОС (FIFO у UART всего 16 байт)
        conn.sendall(data[i:i + 8])
        conn.settimeout(3)
        try:
            while True:
                c = conn.recv(1)
                if not c:
                    return False
                if c == b"+":
                    break
        except socket.timeout:
            pass
    conn.settimeout(None)          # иначе следующий recv в serve() упадёт через 3 с и мост разорвёт связь
    return True


def serve(port, mock):
    srv = socket.socket()
    srv.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    srv.bind(("127.0.0.1", port))
    srv.listen(1)
    print(f"Жду LastepOS на 127.0.0.1:{port} ... (режим: {'mock' if mock else 'ИИ'})")
    while True:
        conn, _ = srv.accept()
        print("ВМ подключилась")
        buf = b""
        conn.settimeout(None)
        try:
            while True:
                d = conn.recv(256)
                if not d:
                    break
                buf += d
                while b"\n" in buf:
                    line, buf = buf.split(b"\n", 1)
                    if not line.startswith(b"Q:"):
                        continue
                    q = line[2:].decode("utf-8", "replace").strip()
                    if not q:
                        continue
                    print("Вопрос:", q)
                    history.append({"role": "user", "content": q})
                    del history[:-12]
                    try:
                        a = ask(mock)
                    except Exception as e:                     # сеть, ключ, лимиты
                        a = "Ошибка связи с ИИ: " + str(e)[:120]
                    history.append({"role": "assistant", "content": a})
                    print("Ответ:", a)
                    if not send_reply(conn, a):
                        break
        except (ConnectionError, OSError):
            pass
        print("ВМ отключилась")


if __name__ == "__main__":
    ap = argparse.ArgumentParser()
    ap.add_argument("--port", type=int, default=4555)
    ap.add_argument("--mock", action="store_true")
    a = ap.parse_args()
    try:
        serve(a.port, a.mock)
    except KeyboardInterrupt:
        sys.exit(0)
