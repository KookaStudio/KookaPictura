# Design

## Context

The placement validator, source cache, editor and bounded preview decode independently. Adobe describes how [black point compensation changes colour conversion](https://helpx.adobe.com/photoshop/desktop/adjust-color/color-effects-techniques/color-conversion-and-advanced-color-controls.html). The regression oracle is Pictura's own undithered Open.

## Goals / Non-Goals

Preserve the opened colour at native size, including a stored composite after save. Leave unrelated document modes, raw development, file bytes and user preferences alone.

## Decisions

Share a budget-aware reader for CMYK sources in CMYK documents. Use default conversion with dither disabled so one CMYK tuple has one RGB value. Compare effective ICC bytes as Paste does. Bypass host separation on a match and record retained merged plates against decoded RGB for the existing validating writer. Map other sources through the host as before.

## Risks / Trade-offs

Matching ICC bytes conservatively treats differently serialized profiles as distinct. The writer checks each recorded encoding. Blending or resampling can generate new colours that need fresh separation. This does not model custom user intents or claim Photoshop parity.
