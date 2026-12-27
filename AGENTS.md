## Agent skills

### Issue tracker

Issues are tracked in GitHub Issues for gullomagico/diffuscore, using the `gh` CLI. See `docs/agents/issue-tracker.md`.

### Triage labels

Uses the five default triage labels as-is (`needs-triage`, `needs-info`, `ready-for-agent`, `ready-for-human`, `wontfix`). See `docs/agents/triage-labels.md`.

### Domain docs

Single-context: one `GLOSSARY.md` and `docs/adr/` at the repo root. See `docs/agents/domain.md`.

## Build

Agents build in `/tmp/diffuscore-debug` (Debug, Ninja). The repo's `build*/` folders belong to the host, which builds this same working tree at the same time with a newer glibc: their binaries fail to run in the sandbox. From the repo root:

```sh
# Reuse the host's JUCE and Catch2 sources if any build folder has them; otherwise they are downloaded.
deps=$(ls -d "$PWD"/build*/_deps 2>/dev/null | head -n1)
cmake --preset debug -B /tmp/diffuscore-debug ${deps:+-DFETCHCONTENT_SOURCE_DIR_JUCE=$deps/juce-src -DFETCHCONTENT_SOURCE_DIR_CATCH2=$deps/catch2-src}
cmake --build /tmp/diffuscore-debug
ctest --test-dir /tmp/diffuscore-debug --output-on-failure
```

## Running the app

To look at the app, click in it or take a screenshot, use `scripts/gui.sh` (run it without arguments for its usage): it runs the build above on a virtual display, with its own settings and sample Projects.
