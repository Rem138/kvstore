# kvstore

Многопоточное in-memory key-value хранилище на C++17 (упрощённый аналог Redis). Работает по TCP, поддерживает TTL для ключей и сохранение состояния на диск через append-only log (AOF).

Без сторонних библиотек — только стандартная библиотека C++17 и POSIX-сокеты.

## Запуск одной командой

Локально:

```bash
make run
```

Через Docker:

```bash
docker compose up
```

По умолчанию сервер слушает `127.0.0.1:6380` и пишет лог в `kvstore.aof`. Параметры можно поменять флагами:

```bash
./kvstore --host 127.0.0.1 --port 6380 --aof data.aof
./kvstore --no-aof
```

## Пример работы

Подключиться можно через `nc` (netcat) или `telnet`:

```text
$ nc 127.0.0.1 6380
PING
PONG
SET user:1 "Ivan Petrov"
OK
GET user:1
Ivan Petrov
SET session:42 active EX 30
OK
TTL session:42
28
STATS
keys=2 hits=1 misses=0 sets=2 dels=0 expired=0
COMPACT
OK
QUIT
BYE
```

## Поддерживаемые команды

* `SET <key> <value> [EX <seconds>]` — записать ключ (можно в кавычках для значений с пробелами)
* `GET <key>` — получить значение
* `DEL <key>` — удалить ключ (`1` если удалён, `0` если не было)
* `EXISTS <key>` — проверить наличие (`1` / `0`)
* `TTL <key>` — остаток жизни в секундах (`-1` без TTL, `-2` нет ключа)
* `KEYS` — список всех активных ключей
* `STATS` — счётчики обращений и ключей
* `COMPACT` / `SAVE` — переписать AOF-файл, убрав устаревшие и удалённые записи
* `PING` / `QUIT`

## Тесты

```bash
make test
```

## Структура

* `src/store.*` — потокобезопасное хранилище (`std::shared_mutex`) с ленивым и фоновым удалением просроченных ключей
* `src/aof.*` — запись операций в AOF, восстановление при старте и компакция
* `src/protocol.*` — разбор текстовых команд и маршрутизация
* `src/server.*` — многопоточный TCP-сервер
* `tests/test_store.cpp` — юнит-тесты
