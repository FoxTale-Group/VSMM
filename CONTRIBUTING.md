# Contributing to VSMM

Thank you for your help with the Vintage Story Mod Manager. This guide tells you how we work on issues, branches,
commits, pull requests, code style and tests.

When you take part, you accept our [Code of Conduct](CODE_OF_CONDUCT.md).

## Contents

- [Questions, bugs and ideas](#questions-bugs-and-ideas)
- [Setting up](#setting-up)
- [Project layout](#project-layout)
- [Branches](#branches)
- [Commits](#commits)
- [Pull requests](#pull-requests)
- [Code style](#code-style)
- [Tests](#tests)
- [Documentation](#documentation)
- [Releases](#releases)
- [License](#license)

## Questions, bugs and ideas

- **Questions and help:** Use [GitHub Discussions](https://github.com/FoxTale-Group/VSMM/discussions), not issues.
- **Bugs:** Open a [Bug report](https://github.com/FoxTale-Group/VSMM/issues/new/choose). Include your OS, the VSMM
  version and the steps to reproduce the bug.
- **Ideas:** Open a *Feature request*. When maintainers approve the idea, a *Feature implementation* issue sets the
  scope of the work. Coding starts after that.

Before you start, look at the [project board](https://github.com/orgs/FoxTale-Group/projects/2/views/4) and the
existing issues. Make sure that nobody else works on the same change. If you want to work on an issue, write a comment
on it. This prevents two people from doing the same work.

## Setting up

Install the dependencies and build the project. [Building from source](README.md#building-from-source) gives the
steps. For development, use a **Debug** build. The build configures tests only for `Debug` and `RelWithDebInfo`, and
Release builds remove the debug output.

```bash
./scripts/build.py -d       # Debug build into build-debug/
./scripts/build.py -d -r    # Debug build, then run the app
./scripts/build.py -t       # Debug build, then run all tests
```

To use CMake directly, run these commands:

```bash
cmake -G Ninja -S . -B build-debug -DCMAKE_BUILD_TYPE=Debug
cmake --build build-debug
ctest --test-dir build-debug --output-on-failure
```

> [!TIP]
> On Linux, Qt sends log output to journald when journald is available. With `QT_FORCE_STDERR_LOGGING=1`, the app
> writes the logs to your terminal.

## Project layout

This section describes how the code is organized. The names in it are only examples. Directories and files can
change.

- **Backend (C++):** Each backend component is a shared library in its own directory, for example `modstore` or
  `modloader`. A component uses other components only through abstract interfaces, for example `IModStore`. All
  interfaces are in one shared library. The application startup code creates the components and connects them.
- **C++ types in QML:** A component that QML uses is also a QML module, for example `VSMM.ModStore`.
- **User interface (QML):** The QML code is in QML modules with a `VSMM.<Name>` URI, for example `VSMM.Theme` or
  `VSMM.UIComponents`. Each module has its own directory. The main window and the top-level dialogs are outside
  these modules.
- **Assets:** The app logo is in the top-level assets directory, because packaging also uses it. The icons for the
  user interface are in a QML module.
- **Tests:** Each component has its own test directory with its unit tests and integration tests. The shared mocks
  and test helpers are separate libraries.
- **Documentation:** The docs directory has the QDoc developer reference and the images for the README. CI publishes
  the reference to [GitHub Pages](https://foxtale-group.github.io/VSMM/).
- **Scripts:** Python scripts that build the app and the AppImage.
- **Packaging:** CMake files and resources that make the Linux and Windows packages.

The `@foxtale-group/vsmm-backend` team owns the C++ code. The `@foxtale-group/vsmm-frontend` team owns the QML and
the icons. [CODEOWNERS](.github/CODEOWNERS) gives the full list. A code owner must approve changes to the files that
the team owns.

## Branches

Create your branch from `main`. Start the branch name with the change type. You can add the issue number after it:

```
feat/206-read-modicons-from-local-mod-archives
fix/stale-mods-selected
refactor/modloader-api-root
```

Put one logical change on each branch. If a change needs several steps, split it into stacked branches. Each stacked
branch has one commit and its own pull request. There is one exception: a feature commit and the commit that adds its
tests can share a branch.

## Commits

We use [Conventional Commits](https://www.conventionalcommits.org/). CI rejects commits and pull request titles that
do not use this format.

```
type(scope): Past-tense summary starting with a capital letter

- Short bullet per notable change
- Use backticks for identifiers, like `ModStore::reload()`

IMPORTANT: one line for anything users or other contributors must act on
```

- **Allowed types:** `feat`, `fix`, `perf`, `refactor`, `test`, `deps`, `docs`, `build`, `ci`, `tooling`, `chore`,
  `revert`. Only the release bot uses `chore(release)`.
- **Scope:** Always give a scope. The scope is usually the component or area, for example `modstore`, `modloader`,
  `imgprovider`, `config`, `ui`, `qml` or `packaging`.
- **Summary:** Write the summary in the past tense: `Added ...`, `Fixed ...`, `Removed ...`.
- **`IMPORTANT:`** Use this line for a change in behavior that other people must know about. Examples are a removed
  QML property, a moved cache directory, or settings that reset.
- **Breaking changes:** Mark a breaking change in one of these two ways. Each mark increases the major version.
  - Put `!` before the colon, for example `feat(config)!: Moved the settings to a new file`.
  - Add a `BREAKING CHANGE:` footer as the last paragraph of the commit message, for example
    `BREAKING CHANGE: The app does not read the old settings file`.
- **Signatures:** Sign every commit with a GPG or SSH key. `main` accepts only commits with verified signatures. Add a
  sign-off line with `git commit -s`.

The commit type also sets the next version and the changelog section:

| Type | Version bump | Changelog section |
|---|---|---|
| Any type with `!`, or a `BREAKING CHANGE:` footer | major | the section of its type |
| `feat` | minor | Features |
| `fix`, `perf`, `refactor`, `test`, `deps` | patch | Bug Fixes, Performance, Refactor, Testing, Dependencies |
| `docs`, `build`, `ci`, `tooling`, `chore`, `revert` | none | not included |

The changelog also excludes commits with the scopes `ci`, `build`, `chore`, `docs`, `style` or `tooling`. Only
commits from merged pull requests go into the changelog.

## Pull requests

- Use the same Conventional Commits format for the PR title. A squash merge uses the title as the commit subject on
  `main`.
- Link the issue that the PR closes, for example `Closes #123`.
- A workflow adds labels automatically from the changed files.

Before a maintainer can merge a PR into `main`, all of these conditions must be true:

- The checks `conventional-pr-commits`, `Build`, `Test`, `build-windows` and `Build & Test AppImage` pass.
- The branch is up to date with `main`.
- At least one approval comes from a code owner of the changed files.
- Every review thread is resolved.

Codecov adds a comment to the PR with the coverage of the changed lines. The 80% patch target does not block the
merge. But we expect tests for new code.

## Code style

- **Formatting:** Run `clang-format` on the changed C++ files. The `.clang-format` file uses the LLVM style with
  4-space indentation and a 120-column limit.
- **Language:** The code uses C++23. The build treats warnings as errors (`-Wall -Wextra -Wpedantic -Werror`,
  `/W4 /WX` on MSVC). As a result, the code must compile without warnings on GCC, Clang and MSVC.
- **Comments:** Write each comment as one short line that starts in lowercase. Do not add a period at the end. Do not
  use backticks, Markdown or banner comments. Explain why the code does something, not what it does.

  ```cpp
  // let localmodlistmodel drop its rows while the entries are still readable
  ```

- **Dependencies between components:** Components use each other only through the interfaces in `src/interfaces/`.
  Then you can test each component with mocks.
- **QML registration:** Use `QML_NAMED_ELEMENT(Name)`, never a bare `QML_ELEMENT`. Every QML module, in C++ or QML,
  has a `VSMM.<Name>` URI.
- **Logging:** Give each component its own logging category, for example
  `Q_STATIC_LOGGING_CATEGORY(cModStore, "modstore")`. Log with `qCDebug`, `qCInfo`, `qCWarning` and `qCCritical`.
- **Fatal guards:** A `qCFatal` stops the app, so tests cannot cover it. Put coverage markers around the full guard:

  ```cpp
  // GCOVR_EXCL_START
  if (!store) {
      qCFatal(cModLoader, "ModStore is null");
      return;
  }
  // GCOVR_EXCL_STOP
  ```

- **Helpers:** Add a helper function only when the code that it replaces is large and repeats in many places. Keep
  small snippets inline.

## Tests

Tests use [Qt Test](https://doc.qt.io/qt-6/qtest-overview.html). They are in `src/tests/<component>/`. Each
component has a maximum of two test suites:

- **`<Component>UnitTest`:** Tests the component with mocks from `src/tests/mocks/` for all of its dependencies. It
  uses no real collaborators. If a mock is missing, add it. If the dependency has no interface yet, add one in
  `src/interfaces/`.
- **`<Component>IntegrationTest`:** Uses only real implementations, no mocks.

### Adding a test suite

Register the suite in the `CMakeLists.txt` of the component. Add JUnit output, because CI uploads it to Codecov:

```cmake
qt_add_executable(FooUnitTest FooUnitTest.cpp)
add_test(NAME FooUnitTest COMMAND FooUnitTest
        -o -,txt -o ${CMAKE_CURRENT_BINARY_DIR}/FooUnitTest.junit.xml,junitxml)
target_link_libraries(FooUnitTest PUBLIC Qt6::Test Foo TestMocks TestUtils)
```

### Writing tests

- Name each test function as a sentence that describes the behavior, for example
  `aCachedIconIsServedWithoutASecondRequest`.
- Do not use spaces in data tags: write `missing-zip`, not `missing zip`. Then you can run a single row from the
  command line.
- Use `QTest::ignoreMessage` for expected log output. If the message does not appear, the test fails. Do not install a
  message handler that silences all output. If a fixture causes the same message in many tests, correct the fixture.
- Do not use `Q_ASSERT` in tests. In a helper that returns a value, call `QTest::qVerify(...)` directly.
- Do not use `QTest::qWait`. Wait with `QSignalSpy` and `QTRY_VERIFY` or `QTRY_COMPARE`. The `QTRY_*` expression must
  have no side effects.
- Each test function must pass when it runs alone, not only in the full suite. To run one function, give its name:

  ```bash
  ./build-debug/bin/tests/modstore/ModStoreUnitTest freshStoreIsEmptyAndWaitsForTheFirstScan
  ```

- Keep the suites fast. Do not wait longer than the tested behavior needs.
- To skip a platform-specific test, use a macro that an `#ifdef` defines, for example `SKIP_WITHOUT_POSIX_SHELL()`.
  Do not remove test functions with `#if`, because moc does not see functions inside an `#if`.
- If a test uses user directories, call `QStandardPaths::setTestModeEnabled(true)`. Then the test does not read or
  write your real settings.

### Coverage

CI measures coverage with GCC and gcovr. To measure coverage on your computer, run these commands:

```bash
cmake -G Ninja -S . -B build-coverage -DCMAKE_BUILD_TYPE=Debug -DENABLE_COVERAGE=ON
cmake --build build-coverage && ctest --test-dir build-coverage
gcovr --root . build-coverage --filter 'src/' --exclude 'src/tests/'
```

The coverage report excludes `src/main.cpp`, `src/App.*` and the tests.

## Documentation

The developer reference uses QDoc and is in `docs/qdoc/src/`. The reference on
[foxtale-group.github.io/VSMM](https://foxtale-group.github.io/VSMM/) comes from `main`. When you add or change a
public class, property or signal, update its page. To build the docs on your computer, run the command below. It needs
the QDoc tool from Qt.

```bash
cmake --build build-debug --target docs
```

Put user-facing changes, for example new install steps or requirements, in the [README](README.md).

## Releases

Maintainers make releases with the manual [Release workflow](.github/workflows/release.yml). The workflow:

- calculates the version from the commit types since the last stable tag
- builds the Linux and Windows packages
- generates the changelog from the merged pull requests
- publishes an immutable GitHub release

You do not need to change the version or edit a changelog.

## License

VSMM is licensed under the [GNU General Public License v3.0](LICENSE). When you contribute, you agree to license your
contributions under the same license.
