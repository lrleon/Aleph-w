# Guía de instalación de Aleph-w

Idioma: Español | [English](INSTALL.md)

Esta guía cubre la instalación de Aleph-w desde el código fuente usando CMake.

---
<a id="install-es-contenido"></a>
## Contenido

- [Prerrequisitos](#install-es-prerrequisitos)
  - [Requisitos de compilador](#install-es-requisitos-de-compilador)
  - [Herramientas de build](#install-es-herramientas-de-build)
  - [Librerías requeridas](#install-es-librerias-requeridas)
  - [Compilar sin GSL](#install-es-sin-gsl)
  - [Librerías opcionales](#install-es-librerias-opcionales)
- [Instalación en Linux](#install-es-instalacion-en-linux)
  - [Ubuntu/Debian](#install-es-ubuntudebian)
  - [Fedora/RHEL](#install-es-fedorarhel)
  - [Arch Linux](#install-es-arch-linux)
- [Compilación desde el código fuente](#install-es-compilacion-desde-el-codigo-fuente)
  - [Build básico](#install-es-build-basico)
  - [Presets de CMake (opcional)](#install-es-presets-de-cmake-opcional)
  - [Opciones de build](#install-es-opciones-de-build)
  - [Tipos de build](#install-es-tipos-de-build)
- [Configuración avanzada](#install-es-configuracion-avanzada)
- [Verificación](#install-es-verificacion)
- [Solución de problemas](#install-es-solucion-de-problemas)

---
<a id="install-es-prerrequisitos"></a>
## Prerrequisitos

<a id="install-es-requisitos-de-compilador"></a>
### Requisitos de compilador

Aleph-w requiere un compilador moderno con soporte completo de C++20 (C++17 y C++23 también están soportados):

| Compilador | Versión mínima | Versiones probadas | Estado |
|-----------|-----------------|-------------------|--------|
| **GCC** | 11.0 | 11, 12, 13 | ✅ Soportado |
| **Clang** | 14.0 | 14, 15, 16 | ✅ Soportado |
| **MSVC** | - | - | ❌ No soportado |

<a id="install-es-herramientas-de-build"></a>
### Herramientas de build

- **CMake** 3.18+ (3.21+ si usas `CMakePresets.json`)
- **Make** o **Ninja** (Ninja recomendado)

<a id="install-es-librerias-requeridas"></a>
### Librerías requeridas

Esta rama enlaza contra:

| Librería | Paquete (Ubuntu/Debian) | Propósito |
|---------|--------------------------|-----------|
| **GMP + gmpxx** | `libgmp-dev` | enteros/racionales multiprecisión (incluye bindings C++) |
| **MPFR** | `libmpfr-dev` | punto flotante multiprecisión |
| **GSL (+ gslcblas)** | `libgsl-dev` | Aleph no la usa desde 7.4.0, pero la enlaza mientras `ALEPH_WITH_GSL` esté en ON, lo predeterminado hasta 8.0.0 (ver [Compilar sin GSL](#install-es-sin-gsl)) |
| **X11** | `libx11-dev` | dependencia de enlace |

Threads (pthreads) son requeridos y normalmente vienen con la libc del sistema (no suele hacer falta un paquete aparte).

<a id="install-es-sin-gsl"></a>
### Compilar sin GSL

Desde 7.4.0, Aleph no usa GSL: los números aleatorios de sus estructuras y
generadores aleatorizados salen de `Gsl_Compatible_Rng` (`ah-random.H`), que
da, para cada semilla, los números de `gsl_rng_mt19937` de GSL. Mientras la
opción de CMake `ALEPH_WITH_GSL` esté en ON, lo predeterminado hasta 8.0.0,
Aleph sigue enlazando GSL y pasándola a los programas que enlazan
`Aleph::Aleph`, como antes, para los que usan GSL a través de Aleph. Para
compilar sin GSL, que entonces no hace falta instalar:

```bash
cmake -S . -B build -G Ninja -DALEPH_WITH_GSL=OFF
```

Así, Aleph ni enlaza ni pasa GSL, sus paquetes no dependen de ella, y define
`ALEPH_WITH_GSL=0` para sus consumidores: queda fuera el `gsl_rng_object()`
desaprobado de las estructuras aleatorizadas, cuyo generador da `rng()`. Los
comandos de enlace de esta guía no necesitan entonces `-lgsl -lgslcblas`.
`find_package(Aleph)` pone en `Aleph_WITH_GSL` con qué se compiló el
paquete.

<a id="install-es-librerias-opcionales"></a>
### Librerías opcionales

| Librería | Paquete | Propósito |
|---------|---------|-----------|
| **GoogleTest** | `libgtest-dev` | tests (auto-fetch si no está instalado) |

Auto-fetch de GoogleTest requiere acceso a red; usa `-DALEPH_FETCH_GTEST=OFF` para desactivarlo (y/o `-DBUILD_TESTS=OFF`).

**Nota:** Las siguientes dependencias **ya no son necesarias**:
- ~~`autosprintf` / `gettext`~~ (removidas)
- ~~`nana`~~ (removida)
- ~~`m4`~~ (removida)
- ~~`xutils-dev`~~ (ya no se usa Imakefile/xmkmf)

---

<a id="install-es-instalacion-en-linux"></a>
## Instalación en Linux

<a id="install-es-ubuntudebian"></a>
### Ubuntu/Debian

```bash
sudo apt-get update

# Compilador (elige uno)
sudo apt-get install -y g++      # GCC
sudo apt-get install -y clang    # Clang (alternativa)

# Herramientas
sudo apt-get install -y cmake ninja-build

# Librerías requeridas
sudo apt-get install -y \
  libgmp-dev \
  libmpfr-dev \
  libgsl-dev \
  libx11-dev

# Opcional: GoogleTest (si no quieres auto-fetch o estás offline)
sudo apt-get install -y libgtest-dev
```

<a id="install-es-fedorarhel"></a>
### Fedora/RHEL

```bash
sudo dnf install -y gcc-c++      # GCC
# sudo dnf install -y clang      # Clang (alternativa)

sudo dnf install -y cmake ninja-build

sudo dnf install -y \
  gmp-devel \
  mpfr-devel \
  gsl-devel \
  libX11-devel

sudo dnf install -y gtest-devel
```

<a id="install-es-arch-linux"></a>
### Arch Linux

```bash
sudo pacman -S gcc
# sudo pacman -S clang

sudo pacman -S cmake ninja

sudo pacman -S gmp mpfr gsl libx11
sudo pacman -S gtest
```

---

<a id="install-es-compilacion-desde-el-codigo-fuente"></a>
## Compilación desde el código fuente

<a id="install-es-build-basico"></a>
### Build básico

```bash
git clone https://github.com/lrleon/Aleph-w.git
cd Aleph-w

cmake -S . -B build -G Ninja
cmake --build build --parallel

# Tests (opcional pero recomendado)
ctest --test-dir build --output-on-failure

# Instalación (opcional)
sudo cmake --install build
```

<a id="install-es-presets-de-cmake-opcional"></a>
### Presets de CMake (opcional)

Si tienes CMake 3.21+, puedes usar `CMakePresets.json`:

```bash
cmake --preset default
cmake --build --preset default
ctest --preset default
```

Para reproducir localmente el job de GitHub Actions `clang + libc++` en Ubuntu:

```bash
scripts/run_clang_libcxx_ci_local.sh
```

El script recompila GoogleTest con `clang++` y `libc++`, configura el preset
`clang-libcxx-ci`, compila el proyecto y ejecuta `ctest`. Supone que existe un
toolchain funcional de Clang/libc++ y que las fuentes de GoogleTest están en
`/usr/src` (como ocurre al instalar `libgtest-dev`). Si tu instalación de
`libc++` está fuera de las rutas del sistema, exporta
`LIBCXX_SYSROOT=/ruta/al/sysroot` antes de ejecutarlo.

**Alternativa usando Make:**

```bash
cmake -S . -B build
cmake --build build -j"$(nproc)"
```

<a id="install-es-opciones-de-build"></a>
### Opciones de build

| Opción | Default | Descripción |
|-------|---------|-------------|
| `CMAKE_BUILD_TYPE` | `Debug` | `Debug`, `Release`, `RelWithDebInfo`, `MinSizeRel` |
| `ALEPH_CXX_STANDARD` | `20` | estándar C++: `17`, `20`, `23` |
| `BUILD_EXAMPLES` | `ON` | compila ejemplos |
| `BUILD_TESTS` | `ON` | compila suite de tests |
| `BUILD_OPTIMIZED` | `OFF` | conveniencia: si no defines `CMAKE_BUILD_TYPE`, usa `Release` |
| `ALEPH_USE_LIBCXX` | `OFF` | con Clang, enlaza los targets C++ contra `libc++` en lugar de la librería estándar por defecto |

Ejemplo:

```bash
cmake -S . -B build -G Ninja \
  -DCMAKE_BUILD_TYPE=Release \
  -DALEPH_CXX_STANDARD=20 \
  -DBUILD_EXAMPLES=ON \
  -DBUILD_TESTS=ON

cmake --build build --parallel
```

<a id="install-es-tipos-de-build"></a>
### Tipos de build

#### Debug (default)

```bash
cmake -S . -B build-debug -DCMAKE_BUILD_TYPE=Debug
cmake --build build-debug --parallel
```

#### Release

```bash
cmake -S . -B build-release -DCMAKE_BUILD_TYPE=Release
cmake --build build-release --parallel
```

Desde la 7.11.0 la biblioteca cumple las reglas de *strict aliasing*, que `-O2` activa: ya no fija `-fno-strict-aliasing` ni se la pasa a los programas que enlazan `Aleph::Aleph`. Si su código guarda referencias a los enlaces de los nodos, vea `ah-aliasing.H`.

#### Release con símbolos (RelWithDebInfo)

```bash
cmake -S . -B build-relwithdebinfo -DCMAKE_BUILD_TYPE=RelWithDebInfo
cmake --build build-relwithdebinfo --parallel
```

#### “Optimized” (conveniencia)

```bash
cmake -S . -B build-optimized -DBUILD_OPTIMIZED=ON
cmake --build build-optimized --parallel
```

Si quieres `-Ofast`, pásalo explícitamente vía `CMAKE_CXX_FLAGS_RELEASE` (con cuidado).

---

<a id="install-es-configuracion-avanzada"></a>
## Configuración avanzada

### Seleccionar estándar C++

```bash
cmake -S . -B build -DALEPH_CXX_STANDARD=17
cmake -S . -B build -DALEPH_CXX_STANDARD=20
cmake -S . -B build -DALEPH_CXX_STANDARD=23
```

### Seleccionar compilador

```bash
cmake -S . -B build -DCMAKE_CXX_COMPILER=g++ -DCMAKE_C_COMPILER=gcc
cmake -S . -B build -DCMAKE_CXX_COMPILER=clang++ -DCMAKE_C_COMPILER=clang
```

### Prefijo de instalación

```bash
cmake -S . -B build -DCMAKE_INSTALL_PREFIX=/opt/aleph
cmake --build build --parallel
sudo cmake --install build
```

### Compilar solo la librería (sin ejemplos/tests)

```bash
cmake -S . -B build -DBUILD_EXAMPLES=OFF -DBUILD_TESTS=OFF
cmake --build build --parallel
```

### Out-of-source build

Recomendado evitar `cmake .` en el directorio fuente:

```bash
cmake -S . -B build     # ✅
cmake .                # ❌
```

---

<a id="install-es-verificacion"></a>
## Verificación

### Ejecutar tests

```bash
ctest --test-dir build --output-on-failure
ctest --test-dir build -V
ctest --test-dir build -j"$(nproc)"

# Ejecutar binarios específicos
./build/Tests/dynlist
./build/Tests/test_dijkstra
./build/Tests/latex_floyd_test
```

Nota: algunos tests largos/de performance están marcados `Disabled/Skipped` intencionalmente; `ctest` los lista al final.

### Sanitizers (ASan/UBSan)

Opción 1: pasar flags globales (instrumenta también `libAleph.a`):

```bash
cmake -S . -B build-asan -G Ninja \
  -DCMAKE_BUILD_TYPE=Debug \
  -DBUILD_TESTS=ON \
  -DBUILD_EXAMPLES=OFF \
  -DCMAKE_CXX_FLAGS="-fsanitize=address,undefined -g" \
  -DCMAKE_C_FLAGS="-fsanitize=address,undefined -g"

cmake --build build-asan --parallel
ctest --test-dir build-asan --output-on-failure
```

### Verificar instalación

```bash
ls /usr/local/lib/libAleph.a
ls /usr/local/include/aleph/
```

Ejemplo mínimo:

```bash
cat > test.cpp << 'EOF'
#include <tpl_dynList.H>
#include <iostream>

int main() {
    Aleph::DynList<int> list = {1, 2, 3, 4, 5};
    list.for_each([](int x) { std::cout << x << " "; });
    std::cout << "\n";
    return 0;
}
EOF

g++ -std=c++20 -I/usr/local/include/aleph test.cpp \
  -L/usr/local/lib -lAleph \
  -lgmpxx -lgmp -lmpfr -lgsl -lgslcblas -lpthread -lX11 -lm \
  -o test

./test
```

### Identificar un paquete instalado

El número de versión no distingue dos commits de una misma versión, ni un
paquete compilado con sanitizers de uno compilado sin ellos. El paquete
instalado registra ambas cosas. Desde CMake, después de `find_package(Aleph)`:

| Variable | Significado |
|----------|-------------|
| `Aleph_VERSION` | Número de versión (`VERSION.txt`) |
| `Aleph_SOURCE_REVISION` | Hash del commit de las fuentes, con `-dirty` al final si había archivos versionados modificados, o `unknown` |
| `Aleph_SANITIZERS` | `TRUE` si se compiló con `ALEPH_USE_SANITIZERS` |
| `Aleph_CONTAINER_ANNOTATIONS` | `TRUE` si se compiló con las anotaciones de AddressSanitizer de `MemArray`, que cambian su layout |

```cmake
find_package(Aleph 7 REQUIRED)
if(NOT Aleph_SOURCE_REVISION STREQUAL "0123456789abcdef0123456789abcdef01234567")
    message(FATAL_ERROR "Aleph-w inesperado: ${Aleph_SOURCE_REVISION} (${Aleph_DIR})")
endif()
target_link_libraries(your_target PRIVATE Aleph::Aleph)
```

Desde C++, la cabecera `aleph-version.H` de la misma instalación da los
mismos valores como macros (`ALEPH_VERSION_STRING`, `ALEPH_SOURCE_REVISION`,
`ALEPH_BUILT_WITH_SANITIZERS`, `ALEPH_BUILT_WITH_CONTAINER_ANNOTATIONS`) y como
`Aleph::Build_Info`.

La revisión se lee al configurar el árbol de compilación: de
`-DALEPH_SOURCE_REVISION=<id>` si el empaquetador la pasa, del commit que
`git archive` escribe en un tarball de fuentes, o de `git rev-parse HEAD` en
un checkout. Nunca se usa la red. Configura desde un árbol limpio para
obtener una revisión sin `-dirty`.

Un paquete compilado con `ALEPH_USE_SANITIZERS=ON` debe consumirse mediante
`Aleph::Aleph`, que lleva las opciones de los sanitizers y la macro de
anotaciones que entonces necesita cada unidad de traducción del programa.

### Verificar un paquete instalado

`scripts/installed_package_check.sh` compila e instala la biblioteca en un
prefijo privado, normal y con sanitizers, y verifica cada paquete desde un
consumidor externo (`consumer/package-check`): su identidad, la configuración
de sanitizers que publica, el C++20 que `Aleph::Aleph` da a un consumidor que
no elige estándar, y que cada cabecera instalada compila por sí sola con la
instalación como única fuente de cabeceras de Aleph, salvo `graph-dry.H`, un
fragmento interno de `tpl_graph.H`, y `xml_graph.H`, que necesita libxml++.

```bash
scripts/installed_package_check.sh                 # ambas variantes, en un directorio temporal
scripts/installed_package_check.sh --variant plain --work /tmp/aleph-check
```

Para verificar un paquete ya instalado:

```bash
cmake -S consumer/package-check -B build-package-check \
      -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=/ruta/al/prefijo
cmake --build build-package-check --parallel
ctest --test-dir build-package-check --output-on-failure
```

---

<a id="install-es-solucion-de-problemas"></a>
## Solución de problemas

### 1) CMake muy viejo

Si tu distro trae CMake < 3.18, actualiza CMake (p.ej. Kitware, backports, etc.).

### 2) GMP/MPFR/GSL no encontrados

Instala los paquetes *-dev/*-devel correspondientes (según la distro). GSL no
hace falta con `-DALEPH_WITH_GSL=OFF` (ver [Compilar sin GSL](#install-es-sin-gsl)).

### 3) X11 no encontrado

Error típico:

```
Could not find X11
```

Instala `libx11-dev` (Ubuntu/Debian) o `libX11-devel` (Fedora/RHEL).

### 4) Tests fallan o GoogleTest no está disponible

```bash
cmake -S . -B build -DBUILD_TESTS=ON -DALEPH_FETCH_GTEST=OFF
```

Si estás offline y no tienes `libgtest-dev`, desactiva tests:

```bash
cmake -S . -B build -DBUILD_TESTS=OFF
```

### 5) Compilador demasiado viejo

Verifica versiones:

```bash
g++ --version
clang++ --version
```

---

## Compilar ejemplos

```bash
cmake -S . -B build -DBUILD_EXAMPLES=ON
cmake --build build --parallel

./build/Examples/dijkstra_example
./build/Examples/mst_example
./build/Examples/network_flow_example
./build/Examples/voronoi_clipped_cells_example /tmp/voronoi_clipped_cells.csv
```

El ejemplo `voronoi_clipped_cells_example` genera celdas Voronoi recortadas
e indexadas por sitio y las exporta en formato CSV/WKT.

---

## Usar Aleph-w en tu proyecto

### Método 1: instalación system-wide

```cmake
find_library(ALEPH_LIB Aleph)
find_path(ALEPH_INCLUDE_DIR tpl_dynList.H PATHS /usr/local/include/aleph)

find_package(Threads REQUIRED)
find_package(X11 REQUIRED)

target_include_directories(your_target PRIVATE ${ALEPH_INCLUDE_DIR})
target_link_libraries(your_target PRIVATE
  ${ALEPH_LIB}
  gmpxx gmp mpfr gsl gslcblas m
  Threads::Threads
  ${X11_LIBRARIES}
)
```

### Método 2: FetchContent

```cmake
include(FetchContent)
FetchContent_Declare(
  aleph-w
  GIT_REPOSITORY https://github.com/lrleon/Aleph-w.git
  GIT_TAG v3
)
FetchContent_MakeAvailable(aleph-w)

target_link_libraries(your_target PRIVATE Aleph)
```

### Método 3: add_subdirectory

```cmake
add_subdirectory(path/to/Aleph-w)
target_link_libraries(your_target PRIVATE Aleph)
```

---

## Obtener ayuda

1. Revisa los issues: https://github.com/lrleon/Aleph-w/issues
2. Incluye en el reporte: OS + versión, compilador + versión, CMake + versión, y el log completo del error.
