#!/usr/bin/env python3
import argparse
import json
from pathlib import Path
import subprocess
import sys


ROOT = Path(__file__).resolve().parents[1]
SUITES = {
    "domain": "Правила турниров",
    "storage": "SQLite и импорт",
    "http": "HTTP и сценарии приложения",
    "frontend": "Экспорт CSV в JavaScript",
}


def run(command, **options):
    return subprocess.run(command, check=True, **options)


def main():
    parser = argparse.ArgumentParser(description="Сборка, список и запуск тестов Турнирной.")
    parser.add_argument("--list", action="store_true", help="показать тесты без сборки и запуска")
    parser.add_argument("--suite", choices=SUITES, help="запустить один набор")
    parser.add_argument("--filter", metavar="REGEX", help="выбрать тесты по имени")
    parser.add_argument("--verbose", "-v", action="store_true", help="показать вывод каждого теста")
    parser.add_argument("--build-dir", type=Path, default=ROOT / "build" / "tests",
                        help="каталог CMake (по умолчанию build/tests)")
    parser.add_argument("--config", default="Release", help="конфигурация сборки")
    args = parser.parse_args()
    build = (ROOT / args.build_dir).resolve()
    run(["cmake", "-S", str(ROOT), "-B", str(build), "-DBUILD_TESTING=ON",
         f"-DCMAKE_BUILD_TYPE={args.config}", f"-DPython3_EXECUTABLE={sys.executable}"])

    ctest = ["ctest", "-C", args.config]
    if args.suite:
        ctest += ["-L", f"^{args.suite}$"]
    if args.filter:
        ctest += ["-R", args.filter]
    report = run(ctest + ["--show-only=json-v1"], cwd=build, stdout=subprocess.PIPE, encoding="utf-8")
    cases = json.loads(report.stdout)["tests"]
    if not cases:
        print("Нет тестов, подходящих под условия. Для frontend нужен Node.js 18+.", file=sys.stderr)
        return 2
    print(f"\nВыбрано тестов: {len(cases)}", flush=True)
    for label, description in SUITES.items():
        names = [case["name"] for case in cases if case["name"].startswith(label + ".")]
        if names:
            print(f"\n{description} ({len(names)})", flush=True)
            for name in names:
                print(f"  {name}", flush=True)
        elif label == "frontend" and not args.suite and not args.filter:
            print("\nJavaScript: набор не зарегистрирован. Требуется Node.js 18+.", flush=True)
    if args.list:
        return 0

    print("\nСборка проекта и тестов", flush=True)
    run(["cmake", "--build", str(build), "--config", args.config])
    print("\nРезультаты тестов", flush=True)
    options = ["--output-on-failure"]
    if args.verbose:
        options.append("--verbose")
    try:
        run(ctest + options, cwd=build)
    finally:
        log = build / "Testing" / "Temporary" / "LastTest.log"
        if log.exists():
            print(f"\nПолный журнал: {log}", flush=True)
    return 0


if __name__ == "__main__":
    sys.stdout.reconfigure(encoding="utf-8")
    sys.stderr.reconfigure(encoding="utf-8")
    try:
        sys.exit(main())
    except FileNotFoundError as error:
        print(f"Не найден инструмент: {error.filename}", file=sys.stderr)
        sys.exit(2)
    except subprocess.CalledProcessError as error:
        print(f"Команда завершилась с ошибкой (код {error.returncode}). Подробности выше.", file=sys.stderr)
        sys.exit(error.returncode if 0 < error.returncode < 256 else 1)
