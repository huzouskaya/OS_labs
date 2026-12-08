# Лабораторная работа №5: Сетевой сервер и клиент с собственным протоколом

## Описание

Кроссплатформенный сетевой сервер и клиент на C, реализующие:
- Собственный протокол `myprot://` для передачи файлов (в том числе >1 ГБ) поверх TCP
- Поддержку HTTP GET для отдачи индексной страницы со списком файлов
- Бесшовную интеграцию с браузером через ассоциацию протокола в ОС

Проект использует **только стандартные системные API** (Winsock на Windows, POSIX sockets на Linux) без сторонних библиотек.

---

## Структура проекта

```
OS_labs/
├── meson.build           # Система сборки
├── platform.h            # OSAL: абстрактный интерфейс сокетов и потоков
├── platform_win.c        # Реализация OSAL для Windows (Winsock)
├── platform_posix.c      # Реализация OSAL для Linux (BSD sockets)
├── server.c              # Сервер (TCP listener + HTTP + myprot)
├── client.c              # Клиент (запрос и сохранение файла)
├── gen_waltz.c           # Генератор тестового аудиофайла (вспомогательный)
└── data/                 # Директория с файлами для раздачи
    ├── test.txt          # Маленький тестовый файл
    └── waltz_dogs.wav    # Большой аудиофайл (>1 ГБ) для проверки потоковой передачи
```

---

## Сборка

### Windows (MinGW / MSYS2)

```powershell
meson setup build --wipe
meson compile -C build
```

### Linux (gcc/clang)

```bash
meson setup build --wipe
meson compile -C build
```

После сборки в папке `build/` появятся `server.exe`/`server` и `client.exe`/`client`.

---

## Запуск

### 1. Подготовьте данные

Создайте папку `data/` в корне проекта и поместите туда файлы для раздачи:

```powershell
mkdir data
echo "Hello, World!" > data\test.txt
```

Для генерации большого аудиофайла (>1 ГБ):

```powershell
gcc gen_waltz.c -o gen_waltz.exe -lm
.\gen_waltz.exe
```

### 2. Запустите сервер

```powershell
.\build\server.exe
```

По умолчанию сервер слушает на `127.0.0.1:8080`. Порт можно изменить:

```powershell
.\build\server.exe 9090
```

### 3. Запустите клиент

```powershell
.\build\client.exe myprot://127.0.0.1:8080/data/test.txt
```

Файл будет сохранён в текущей директории под именем `test.txt`.

### 4. Проверка через браузер

Откройте в браузере:

```
http://127.0.0.1:8080/index.html
```

Вы увидите HTML-страницу со списком файлов из папки `data/`. Ссылки используют протокол `myprot://`.

---

## Проверка целостности больших файлов

После скачивания файла >1 ГБ сравните хеши:

**Windows:**
```powershell
certutil -hashfile data\waltz_dogs.wav MD5
certutil -hashfile waltz_dogs.wav MD5
```

**Linux:**
```bash
md5sum data/waltz_dogs.wav
md5sum waltz_dogs.wav
```

Хеши должны совпадать — это доказывает, что потоковая передача работает без потерь.

---

## Ассоциация протокола с клиентом

### Windows

Создайте файл `register.reg`:

```reg
Windows Registry Editor Version 5.00

[HKEY_CLASSES_ROOT\myprot]
@="URL:My Protocol"
"URL Protocol"=""

[HKEY_CLASSES_ROOT\myprot\shell\open\command]
@="\"C:\\Путь\\К\\OS_labs\\build\\client.exe\" \"%1\""
```

Дважды кликните на файл и подтвердите добавление в реестр.

### Linux

Создайте файл `myclient.desktop`:

```ini
[Desktop Entry]
Type=Application
Name=My Protocol Client
Exec=/путь/к/OS_labs/build/client %u
Terminal=true
MimeType=x-scheme-handler/myprot;
```

Зарегистрируйте:

```bash
xdg-mime default myclient.desktop x-scheme-handler/myprot
```

После регистрации клик по ссылке `myprot://...` в браузере автоматически запустит клиент.

---

## Архитектурные решения

### Почему TCP, а не UDP?

TCP гарантирует доставку и порядок пакетов, что критично для файлов >1 ГБ. UDP потребовал бы реализации надёжности на уровне приложения (ACK, retransmit, контроль перегрузки) — это фактически дублирование TCP.

### Почему потоковая передача?

Файл читается и передаётся кусками по 64 КБ. Буфер переиспользуется, поэтому память не растёт с размером файла. Это позволяет передавать файлы любого размера, ограниченные только местом на диске.

### Как сервер различает HTTP и `myprot://`?

По первым байтам запроса. HTTP всегда начинается с `GET ` или `POST `, наш протокол — с `myprot://`. Это стандартный паттерн мультиплексирования протоколов на одном порту (используется в SMTP/ESMTP и других системах).

### Зачем OSAL (Operating System Abstraction Layer)?

Разные ОС имеют разные API для работы с сокетами: Windows использует Winsock (`socket`, `bind`, `closesocket`), Linux — BSD sockets (`socket`, `bind`, `close`). OSAL скрывает эти различия за единым интерфейсом, позволяя бизнес-логике (`server.c`, `client.c`) оставаться одинаковой для всех платформ.

### Почему данные в памяти, а не на диске?

Запись на диск — дорогой системный вызов. Хранение "горячих" данных в кольцевом буфере и периодический сброс агрегатов — стандартный паттерн в системах мониторинга.

---

## Использованные технологии

| Компонент | Windows | Linux |
|-----------|---------|-------|
| Сокеты | Winsock 2 (`ws2_32.lib`) | POSIX sockets (`sys/socket.h`) |
| Потоки | `CreateThread` | `pthread` |
| Файловый ввод-вывод | `fopen`/`fread` | `fopen`/`fread` |
| Сигналы | `SetConsoleCtrlHandler` | `signal()` |
| Сборка | Meson + Ninja | Meson + Ninja |

Все библиотеки — **системные**, входящие в стандартную поставку ОС. Сторонние зависимости отсутствуют.