# Videam translations

Videam uses gettext through wxWidgets. Source strings are in English and marked with `_()` or `wxPLURAL()`.

## `.po` and `.mo` files

The editable `.po` files contain each source string (`msgid`) and its translation (`msgstr`). `videam.pot` is the template extracted from the source code. CMake compiles the catalogs into `.mo` files, which the application loads at runtime.

## Updating translation texts

Run this target to extract source strings, refresh `videam.pot`, and merge new entries into `en.po` and `es.po`:

```sh
cmake --build --preset windows-gcc --target UpdateTranslations
```

This target requires `xgettext` and `msgmerge`.

## Compiling translations

Run this target to validate the `.po` catalogs and compile them into `.mo` files:

```sh
cmake --build --preset windows-gcc --target VideamTranslations
```

This target requires `msgfmt`. The compiled catalogs are written under the build directory's `locale` folder. Building `Videam` also builds this target.

## Translating

Edit `msgstr` in `es.po`; keep `msgid` unchanged.

- Placeholders such as `%s` and `%lu` are extracted with the message, reordering the translation to fit each language.
- Plural messages are supported, selecting the translation form based on the count.
