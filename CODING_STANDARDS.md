# Coding standards

These rules cover only judgement calls that no tool can check. Formatting belongs to `.clang-format`.

## 1. Define each list of options, and each default value, once, in the core library

Other code must use the definition in `src/core` instead of repeating it: a view or menu that offers every Decibel floor must loop over the core library's list, and code that needs the default floor must take it from there. Labels shown to the performer may stay in the app.

**Why:** a repeated list or default goes out of date without an error when the original changes.

## 2. Put logic that needs no GUI in the core library, with a test

This includes calculations inside views, such as geometry and placement: the view passes in its sizes and positions, and draws or applies the result. A change that adds such logic to `src/core` adds its test to `tests` too.

**Why:** the unit tests link only the core library, so they cannot reach anything left in `src/app`.

## 3. When a change contradicts an ADR, amend or supersede that ADR in the same commit

This applies to any statement in `docs/adr` that the change makes untrue, including its consequences, not only to the main decision.

**Why:** ADRs are read as the current decisions, so an outdated one misleads whoever works on that area next.
