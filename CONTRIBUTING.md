# Contributing to SJ_port

Thank you for helping. Bug reports and pull requests are welcome.

## How this repository works

This public repository holds SJ_port's releases: one commit per release, with the source as it was built. Development happens in a separate repository, and each release is copied here. Because of that:

- **Base your pull request on the latest release** (`main` here).
- **Your pull request is not merged here.** It is applied to the development repository, reviewed and tested there, and the pull request is then closed with a note naming the release that will contain it. That release's commit credits you with a `Co-authored-by:` line.
- If the development repository has moved on since the release, your change may be adjusted to fit. You will see the final form in the next release.

## Before you start

- **Bug reports**: open an issue with what you did, what you expected and what happened, plus the port's version and your Windows version. A save from `SJ_port_data\save\` helps.
- **Behaviour**: v1.0 plays as the 1992 DOS game does, including bugs of the original that change how it plays; [`DEVIATIONS.md`](DEVIATIONS.md) lists every difference. A change that makes the game behave differently from the original is a design decision: open an issue first.
- **Never add a file of the original game** to a pull request, nor any part of one: no pictures, texts, sounds or data extracted from it.

## Building and testing

See the README's "Building from source". Run the tests with `SJPORT_GAME_DIR` set to a **copy** of your `GAME\SPELLJAM` folder, not your installation, and make sure they pass in the `msvc-release` preset. The code builds with `/W4 /WX`: no warnings. Format C files with the repository's `.clang-format`.

## Licence of your contribution

SJ_port's own code is released under CC0 1.0 Universal ([`LICENSE`](LICENSE)). **By opening a pull request you agree that your contribution is released under CC0 1.0 too**, and that you have the right to release it so. Please do not contribute code copied from elsewhere unless its licence allows this.
