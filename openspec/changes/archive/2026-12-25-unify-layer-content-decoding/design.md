# Design

## Context

Layer normalization tries a fill before an adjustment and can also read a vector fill from a vscg block. The current budgeted adjustment fallback calls the public decoder. ContentAlloc stores a deferred error which callers must remember to check after optional parsing.

## Goals / Non-Goals

Preserve the order of candidate selection, opaque raw data, public Option signatures and cumulative accounting. Exclude changes to adjustment layout, encoding, descriptor syntax, supported keys and host-derived limits.

## Decisions

1. Keep the existing DecodeBudget type. Construct a fresh budget with maximum counters only at unbudgeted compatibility boundaries. The default budget would impose host-dependent limits. Preserve checked sizing and fallible reservations in both modes.
2. Route raw and already parsed inputs through one key match per content family. Resolve a descriptor lazily inside a recognized arm so probing an adjustment as a fill consumes no budget. Borrow supplied descriptors without re-parsing or cloning. Keep the clrL version prefix, compact four-byte SoCo and vector header handling local to their input forms. Preserve Grad, Ptrn, Clr priority.
3. Thread a mandatory mutable budget through allocating helpers. Return Result from vector growth, string copying and cube parsing, using Result<Option<T>, PsdError> where malformed input is possible. Keep pure field readers optional. Propagate errors before applying defaults and convert errors to absence only at public Option boundaries. Remove the error slot, finish step and duplicate unlimited cube allocation path.

## Risks / Trade-offs

- A descriptor could be parsed twice during normalization. Exercise raw and parsed inputs with tight budgets and retain cumulative admission tests.
- A failed optional allocation could become a missing field. Exercise refusal after descriptor parsing and during vector growth.
- Shared code can hide common regressions. Assert expected decoded values independently and retain the PSD integration cases.
