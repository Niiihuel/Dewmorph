# Contribuir a Dewmorph

[Read in English](CONTRIBUTING.md)

Gracias por ayudar. Una sola persona mantiene Dewmorph y lee cada issue y cada pull request, así que esta página pide lo que hace rápida la revisión. Podés escribir en **español o en inglés**.

## Cómo ayudar

- **Reportar un error:** la versión, el compositor y su versión, la placa de video, los pasos, y una imagen o un video corto si se ve. Antes fijate que no salgan nombres, notificaciones ni contraseñas.
- **Corregir uno:** si es chico, mandá el pull request directamente.
- **Probarlo en otros lados:** otros compositores, varias pantallas y hardware que el responsable no tiene.
- **Escribir un plugin:** [Plugins](Documentation/Plugins.md) explica cómo, en inglés. No hace falta que esté en este repositorio.
- **Una función nueva, o una dependencia nueva:** abrí primero un issue y esperá la respuesta, para que nadie trabaje en algo que no va a entrar.

## Qué necesita un cambio

- **Se ve y se mueve como en macOS.** Decí con qué lo comparaste y adjuntá las dos imágenes, o las dos grabaciones si se mueve. Si macOS no tiene nada parecido, decilo.
- **Está hecho con Morphglass.** Un control que falta va en [Morphglass](https://github.com/Niiihuel/Morphglass), y lo que falta en el dibujo, en [Lightmorph](https://github.com/Niiihuel/Lightmorph); no a mano acá.
- **Se puede leer** en claro y en oscuro, sobre el vidrio y en los dos idiomas: el texto del código está en inglés, y su español en `Source/Language/Spanish.cpp`.
- **Se arregla sin lo que no está.** No todos tienen batería, Bluetooth o `dewmorph-niri`.
- **Tiene un test** cuando cambia un comportamiento, y **trata de una sola cosa**.

Dale formato al C++ con el `.clang-format` del repositorio. [Build and run](README.md#build-and-run) dice qué necesita; después:

```sh
cmake -G Ninja -S . -B .build/release -DCMAKE_BUILD_TYPE=Release
cmake --build .build/release
cmake --build .build/release --target DewmorphTests && ctest --test-dir .build/release -R Dewmorph
```

GitHub no compila este repositorio, así que contá en el pull request qué ejecutaste y en qué compositor.

## Qué no puede entrar

- **Nada de Apple:** SF Symbols, fuentes, imágenes, fondos, sonidos, ni código sacado de sus sistemas. Medí lo que se ve en la pantalla, y escribí y dibujá lo tuyo.
- **Código que no podés compartir,** o con una licencia que no sea compatible con [MIT](LICENSE). Lo que aportás se publica con esa licencia, y lo que viene de otros conserva la suya en `Licenses`.

## Uso de IA

Las herramientas de IA son bienvenidas, y Dewmorph mismo está escrito con mucha ayuda de ellas. Lo que importa es que una persona entienda el trabajo y responda por él. Las reglas son [las de Morphglass](https://github.com/Niiihuel/Morphglass/blob/main/CONTRIBUTING.es.md#uso-de-ia):

1. **Lo manda una persona.** Los agentes no pueden abrir issues ni pull requests, ni comentar, por su cuenta.
2. **Lo entendés.** Leé, ejecutá y revisá todo antes de pedirle a otra persona que lo haga.
3. **Lo decís.** Nombrá la herramienta en el pull request, y qué hizo.
4. **A las personas les escribís vos.** Los issues, las descripciones y las respuestas van con tus palabras. Traducir está bien, con tu texto original debajo de la traducción.
5. **Afirmás solo lo que comprobaste.** Los resultados, los números y las imágenes salen de ejecuciones reales.

Un pull request que ignore esto puede cerrarse con un enlace a esta página.
