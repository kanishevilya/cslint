#!/usr/bin/env bash

set -u
cd "$(dirname "$0")/.."

CSLINT=build/cslint
OUT=build/demo
mkdir -p "$OUT"

bold=$(tput bold 2>/dev/null || true)
reset=$(tput sgr0 2>/dev/null || true)

step() {
    echo
    echo "${bold}=== $1 ===${reset}"
    if [ "${NO_PAUSE:-0}" != "1" ]; then
        read -r -p "(Enter — продолжить) " _
    fi
}

run() {
    echo "${bold}\$ $*${reset}"
    "$@"
    echo "(exit code: $?)"
}

step "1. Сборка и тесты"
run make --no-print-directory
run make --no-print-directory test

step "2. Программа с ошибками"
run sed -n '15,27p;40,45p' examples/inventory.c

step "3. cslint находит ошибки"
run "$CSLINT" examples/inventory.c

step "4. Корректная программа: предупреждений нет, код возврата 0"
run "$CSLINT" examples/clean.c

step "5. Все проверки и их настройка"
run "$CSLINT" --list-checks
run "$CSLINT" --format=brief -Wno-leak -Wno-unreachable-code examples/inventory.c

step "6. Что видит анализатор: промежуточное представление"
run "$CSLINT" --dump=ir examples/uninitialized.c

step "7. Граф потока управления"
run "$CSLINT" --dot="$OUT/inventory.dot" examples/inventory.c
if command -v dot >/dev/null 2>&1; then
    run dot -Tsvg "$OUT/inventory.dot" -o "$OUT/inventory.svg"
    echo "Откройте $OUT/inventory.svg в браузере."
fi

step "8. Утечки, double free, use-after-free, free для FILE*"
run "$CSLINT" examples/leaks.c

step "9. Статистика"
run "$CSLINT" --stats --format=brief examples/*.c

echo
echo "${bold}Демонстрация закончена.${reset}"
