# flash_storage

- [flash_storage.md](flash_storage.md) — публичный key/value API и общая
  организация двухстраничного append-only storage.
- [internal/](internal/README.md) — физический layout, scan, page rotation,
  RAM index и NVMC access.

Flash Storage не интерпретирует payload и сохраняет неизвестные прикладные
ключи при компактизации.
