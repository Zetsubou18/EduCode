import base64
import subprocess
import sys
import time

helper, model = sys.argv[1:3]
process = subprocess.Popen([helper, model], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)
tests = [
    "# Функция возвращает сумму четных чисел\ndef sum_even(numbers):\n    ",
    "def fibonacci(n):\n    ",
    "colors = ['red', 'green', ",
    'name = ["Alisa", "',
    'name = ["Alisa", ""]\nprint(name)\n\ndef ',
]
for request_id, prefix in enumerate(tests, 1):
    line = f"{request_id}\t{base64.b64encode(prefix.encode()).decode()}\t\n"
    started = time.perf_counter()
    process.stdin.write(line)
    process.stdin.flush()
    result = []
    first_ms = None
    while True:
        parts = process.stdout.readline().rstrip("\n").split("\t")
        assert int(parts[0]) == request_id
        if len(parts) > 2 and parts[2]:
            if first_ms is None:
                first_ms = (time.perf_counter() - started) * 1000
            result.append(base64.b64decode(parts[2]).decode("utf-8"))
        if parts[1] in ("D", "E"):
            assert parts[1] == "D", "".join(result)
            break
    print(f"{request_id}: first {first_ms:.0f} ms, total {(time.perf_counter()-started)*1000:.0f} ms: {''.join(result)!r}")
process.terminate()
process.wait(timeout=5)
