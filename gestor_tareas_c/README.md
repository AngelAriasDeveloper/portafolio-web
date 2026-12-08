# Enfoque

Aplicación de escritorio para administrar tareas en Windows, escrita en C con la API Win32.

## Funciones

- Agregar tareas, marcarlas como completadas y quitarlas.
- Guardar tareas localmente en `%LOCALAPPDATA%/Enfoque/tareas.tsv`.
- Interfaz nativa de Windows, sin dependencias de terceros.

## Compilar

Requisitos: Windows, CMake 3.20 o posterior y un compilador C compatible con Win32.

```powershell
cmake -S . -B build
cmake --build build --config Release
```

El ejecutable publicado junto al código es una compilación para Windows.
