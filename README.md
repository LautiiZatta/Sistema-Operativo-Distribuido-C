# Simulador de Sistema Operativo Distribuido en C

Trabajo Práctico Cuatrimestral · **Sistemas Operativos · UTN FRBA**

Simulador de un sistema operativo distribuido desarrollado en **C** sobre **Linux (Ubuntu)**. El proyecto modela la planificación y ejecución concurrente de procesos (*jobs*), la gestión de memoria y el almacenamiento persistente a través de cuatro módulos independientes que se comunican por red mediante **sockets TCP**.

---

## 👨‍💻 Mi rol en el proyecto

Proyecto desarrollado de forma grupal, donde estuve a cargo del desarrollo e integración del **módulo Planificador** y utilidades compartidas:

- **Planificación de procesos:** Diseño de estructuras PCB, colas de estados (*thread-safe*) e implementación de algoritmos de scheduling **FIFO**, **Round Robin (RR)** y **HRRN** (*Highest Response Ratio Next*).
- **Concurrencia y sincronización:** Servidor multihilo para la gestión de conexiones de `Core`, manejo de `pthreads`, mutex, semáforos POSIX y ordenamiento de locks para prevenir deadlocks y condiciones de carrera.
- **Syscalls y pruebas de integración:** Implementación de handlers para syscalls (`INIT_JOB`, `EXIT`), parseo de archivos de configuración, logging y pruebas distribuidas en entorno multi-host (planificación y estabilidad).

---

## 🛠️ Stack Tecnológico

- **Lenguaje:** C (estándar POSIX)
- **Sistema Operativo:** Linux (Ubuntu)
- **Concurrencia y Red:** Sockets TCP, `pthreads`, Semáforos POSIX, Mutex
- **Librerías y Herramientas:** `so-commons-library`, GCC, Make, Valgrind, Git, GitHub

---

## 🏗️ Arquitectura de Módulos

El sistema se divide en cuatro procesos independientes que interactúan mediante protocolos de mensajería sobre TCP:

- **Planificador:** Coordina el ciclo de vida de los jobs (PCBs), las colas de planificación (FIFO, RR, HRRN), el despacho hacia los Cores y el manejo de syscalls.
- **Core:** Simula la ejecución de instrucciones de los jobs y reporta interrupciones/syscalls al Planificador.
- **Placa:** Administra la memoria principal, la gestión de estructuras en memoria y la comunicación con el almacenamiento.
- **Storage:** Gestiona el almacenamiento persistente y las operaciones de lectura/escritura solicitadas por el sistema.

---

## 🚀 Compilación y ejecución (Linux)

### Requisitos
- Linux (Ubuntu recomendado)
- `gcc`, `make` y [`so-commons-library`](https://github.com/sisoputnfrba/so-commons-library) instalada.

### Pasos

```bash
git clone [https://github.com/LautiiZatta/Sistema-Operativo-Distribuido-C.git](https://github.com/LautiiZatta/Sistema-Operativo-Distribuido-C.git)
cd Sistema-Operativo-Distribuido-C
```

Compilar cada módulo desde su carpeta correspondiente (`planificador`, `core`, `placa`, `storage`):

```bash
cd planificador
make
./bin/planificador planificador.config job_inicial.asm
```