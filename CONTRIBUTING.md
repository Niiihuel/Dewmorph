# Contributing to Dewmorph

[Leer en español](CONTRIBUTING.es.md)

Thank you for helping. One person maintains Dewmorph and reads every issue and pull request, so this page asks for what makes them quick to review. You can write in **English or Spanish**.

## Ways to help

- **Report a bug:** the version, the compositor and its version, the graphics card, the steps, and a picture or a short video if it can be seen. Look first for names, notifications and passwords in the picture.
- **Fix one:** send the pull request directly if it is small.
- **Try it elsewhere:** other compositors, several screens, and hardware that the maintainer does not have.
- **Write a plugin:** [Plugins](Documentation/Plugins.md) tells how. It does not have to be in this repository.
- **A new feature, or a new dependency:** open an issue first and wait for an answer, so that nobody works on something that will not go in.

## What a change needs

- **It looks and moves as macOS's.** Say what you compared it with and attach both pictures, or both recordings if it moves. If macOS has nothing like it, say so.
- **It is made of Morphglass.** A control that is missing goes into [Morphglass](https://github.com/Niiihuel/Morphglass), and what is missing in the drawing into [Lightmorph](https://github.com/Niiihuel/Lightmorph), not by hand here.
- **It can be read** in light and dark, over the glass, and in both languages: the text in the code is in English, and its Spanish is in `Source/Language/Spanish.cpp`.
- **It does without what is not there.** Not everybody has a battery, Bluetooth or `dewmorph-niri`.
- **It has a test** when it changes behavior, and **it is about one thing**.

Format C++ with the repository's `.clang-format`. [Build and run](README.md#build-and-run) has what it needs; then:

```sh
cmake -G Ninja -S . -B .build/release -DCMAKE_BUILD_TYPE=Release
cmake --build .build/release
cmake --build .build/release --target DewmorphTests && ctest --test-dir .build/release -R Dewmorph
```

GitHub does not build this repository, so say in the pull request what you ran, and in which compositor.

## What cannot go in

- **Anything of Apple's:** SF Symbols, fonts, pictures, wallpapers, sounds, or code taken out of its systems. Measure what is on the screen, and write and draw your own.
- **Code that you may not share,** or whose license does not fit with [MIT](LICENSE). What you contribute is published under that license, and what comes from others keeps its own in `Licenses`.

## Using AI

AI tools are welcome, and Dewmorph itself is written with a lot of help from them. What matters is that a person understands the work and answers for it. The rules are [Morphglass's](https://github.com/Niiihuel/Morphglass/blob/main/CONTRIBUTING.md#using-ai):

1. **A person sends it.** Agents may not open issues or pull requests, or comment, by themselves.
2. **You understand it.** Read, run and review all of it before you ask someone else to.
3. **You say so.** Name the tool in the pull request, and what it did.
4. **You write to people yourself.** Issues, descriptions and replies are in your own words. Translating is fine, with your original text under the translation.
5. **You claim only what you checked.** Results, numbers and pictures come from real runs.

A pull request that ignores this may be closed with a link to this page.
