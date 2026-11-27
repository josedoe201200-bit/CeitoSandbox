# CeitoSandbox

Aplicación nativa para Windows, en C++20 y Win32. Prepara sesiones, recibe archivos por arrastrar y soltar o con el selector de archivos, y ofrece ejecutarlos en Windows Sandbox mediante un archivo `.wsb` temporal. Copia los archivos a `%LOCALAPPDATA%\CeitoSandbox\Session_<GUID>\Desktop` y elimina la carpeta al cerrar la sesión. Windows solo permite una instancia de Windows Sandbox abierta a la vez; las pestañas organizan sesiones preparadas, no varias máquinas ejecutándose en paralelo.

La página **Configuración** ofrece cuatro temas (Obsidiana, Océano, Grafito y Claro), animaciones opcionales y texto grande. Las preferencias se guardan en `%LOCALAPPDATA%\CeitoSandbox\settings.ini`.

## Límite de seguridad

CeitoSandbox no implementa un hipervisor propio ni incrusta el escritorio invitado dentro de su ventana. Para ejecutar archivos usa Windows Sandbox, que abre el invitado en una ventana aparte. El invitado recibe la carpeta de entrada en modo de solo lectura, con red, portapapeles, micrófono, cámara y redirección de impresoras desactivados. Los cambios del invitado desaparecen al cerrarlo.

Los objetos `HDESK` separan ventanas y entradas de escritorio dentro de una misma sesión de Windows, pero no crean otro kernel de Windows. AppContainer puede restringir recursos concedidos a un proceso, pero no equivale a arrancar un Windows invitado general. Copiar `System32` y redirigir carpetas tampoco reproduce los servicios, el registro ni el kernel requeridos para arrancar otro Windows.

Windows Sandbox debe estar disponible y habilitado en el equipo. Windows Sandbox usa virtualización basada en hipervisor. Si no está disponible, CeitoSandbox no ejecuta el archivo en el host. Algunas aplicaciones de Windows, como ciertos ejecutables de bandeja de entrada, pueden requerir archivos del sistema del invitado y no funcionar al copiar solo el ejecutable.

## Compilar

Requisitos de desarrollo: Windows, Visual Studio 2022 con el componente C++ de escritorio y CMake 3.22 o posterior. No se requieren bibliotecas de terceros.

```powershell
cmake -S . -B build -A x64
cmake --build build --config Release
```

MSVC compila con runtime estático (`/MT`) para evitar la dependencia del Visual C++ Redistributable. Windows sigue proporcionando las DLL del sistema. Con el generador de Visual Studio, el binario queda en `build\Release\CeitoSandbox.exe`; con Ninja queda en `build\CeitoSandbox.exe`.

## Estructura

- `src/MainWindow.cpp`: ventana Win32, sesiones, selector de archivos y drag and drop.
- `src/WindowsSandboxLauncher.cpp`: configuración temporal de Windows Sandbox con carpeta de solo lectura y restricciones de red y portapapeles.
- `src/StorageVirtualizer.cpp`: copiado a una carpeta temporal por sesión (sin virtualización real).
- `src/app.rc.in`, `assets/ceito.ico`: recurso del icono basado en la imagen proporcionada.
- `CMakeLists.txt`: configuración C++20/MSVC.

Los siguientes componentes de la idea original no se simulan en esta versión: `DesktopVM`, captura de escritorio invitado, redirección de entrada a una VM, registro CoW, límites de CPU/RAM y reglas WFP. Añadirlos como si fueran aislamiento completo sería inseguro y engañoso.
