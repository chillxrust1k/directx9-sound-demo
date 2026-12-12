# DirectX 9: DirectSound vs XAudio2

Лабораторные по программированию графики и звука (ПГиЗ, 7 семестр). Одна и та же сцена на **Direct3D 9** написана в двух вариантах, которые отличаются только звуковой подсистемой: **DirectSound** и **XAudio2**. Так удобно сравнить два API на одной задаче.

![Демо](docs/demo.gif)

## Что делает программа

- Три цветных куба (вершинный и индексный буферы, `DrawIndexedPrimitive`), Z-буфер.
- Матрицы вида, перспективной проекции и поворота посчитаны вручную, без D3DX.
- Каждое действие с клавиатуры озвучено своим коротким тоном из `sounds/`.
- WAV-файлы разбираются вручную: поиск чанков `fmt ` и `data` в RIFF.

| Клавиши | Действие |
|---|---|
| ← → ↑ ↓ | перемещение |
| Q / E | вращение |
| W / S | масштаб |

## Сравнение звуковых API

| | DirectSound (`directsound/`) | XAudio2 (`xaudio2/`) |
|---|---|---|
| Статус API | устаревший, оставлен для совместимости | актуальный, часть Windows SDK |
| Инициализация | `DirectSoundCreate8` + `SetCooperativeLevel(hWnd)`, нужен дескриптор окна | `CoInitializeEx` + `XAudio2Create` + mastering voice, окно не нужно |
| Хранение звука | вторичный буфер `IDirectSoundBuffer`, данные копируются через `Lock`/`Unlock` | свой массив байт в памяти + `IXAudio2SourceVoice` на каждый звук |
| Воспроизведение | `SetCurrentPosition(0)` + `Play` | `SubmitSourceBuffer` + `Start` |
| Проверка «уже играет» | `GetStatus` и флаг `DSBSTATUS_PLAYING` | `GetState().BuffersQueued` |
| Освобождение | `Release` у буферов и устройства | `DestroyVoice` у голосов, `Release`, `CoUninitialize` |

Вывод: XAudio2 требует чуть больше кода на старте, зато не привязан к окну, работает через граф голосов и позволяет добавлять эффекты и микширование без смены архитектуры.

## Сборка

Нужны Windows, Visual Studio с компонентом «Разработка классических приложений на C++» и CMake.

```
cmake -S . -B build
cmake --build build --config Release
```

В `build/Release/` появятся `demo_directsound.exe` и `demo_xaudio2.exe`, рядом скопируется папка `sounds/`.

Звуки можно пересоздать скриптом `sounds/gen_sounds.ps1` (синусоиды 0,15 с, 22 050 Гц). Запускать из корня репозитория.
