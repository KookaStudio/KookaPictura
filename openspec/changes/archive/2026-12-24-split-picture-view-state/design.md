## Context

DocumentSession owns the document and history. PictureViewRust owns caches, user preferences and queued work with different lifetimes.

## Goals / Non-Goals

Group related fields and make replacement reset each domain in one place. Keep existing bridge signatures, filter parameter formats and codec settings.

## Decisions

Keep independent owners on PictureViewRust so Rust can borrow the document and another domain separately. Use private fields, small operations and reset_for_document methods. Reset pending save choices as one value. Preserve last-filter settings, proof preferences and in-flight save bookkeeping. Keep Qt-accessible test controls through typed injection because a Rust test-only build would exclude them from the Qt suites.

## Risks / Trade-offs

Cancelling a worker and dropping its bookkeeping have different effects. Retain the current cancellation order and generation checks. Separate preview dismissal from document replacement where their lifetimes differ.
