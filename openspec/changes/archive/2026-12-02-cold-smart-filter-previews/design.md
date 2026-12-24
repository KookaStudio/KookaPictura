## Admission and rendering

Keep #1701's ready-cache and warm-stage routes. A miss may prepare the active embedded PSD/PSB only after the same candidate, prefix, layer-route, full-document staging and input sampling checks. Determine the room left after the existing staging estimate, capped by the active source-cache budget. Bound cold decode working space to at most 16 MiB of that room. Reserve transient space non-evictingly with the process memory governor on the worker. Before releasing that allowance, acquire a separate reservation for the retained plane. The smaller reservation travels with the pixels through the worker mailbox and lasts until the preview discards them. If either reservation cannot fit, refuse the preview. Use the existing explicitly budgeted PSD reader with its historical color-conversion policy. Split the work allowance between the document and tile budgets, with headroom for the input copies and merged source preparation. Bound the encoded payload by the same per-part allowance. A decode without usable stored merged pixels and a source with stack mode do not qualify. Only the stored merged source is taken. Do not recursively composite embedded content or start a display tile build to satisfy a miss.

Pass the prepared pixels directly to the existing detached staging path and recheck admission before allocating the rendered preview. Keep this source private to the view's active preview so cache eviction and shared cache state cannot affect the worker result. Staged rendering and the final proxy reduction use the existing scale, scope and mask rules. The follow-up makes no stronger promise about reduced Shear than the verified predecessor.

## Host colour

Map the merged pixels into the host document's mode as the shared source cache does (#1964), so a CMYK host previews through its profile. Key the prepared source by the host's profile resources as well as the payload, and refuse it for another host state.

## Worker and dialog lifetime

Decode inside the cancellable preview worker that Gallery, its thumbnail sample and the Shear pane share (#945). There is no separate decode job: the request, its cancellation and its stale-result check stay in one place. The UI thread never decodes; a synchronous preview only reads ready pixels.

Keep the prepared source in a slot the view's preview workers share, so a control change filters again without decoding again. Identify it by document generation, content revision, layer path and payload identity. A worker holds the slot for the bounded decode, so concurrent canvas and thumbnail requests decode once. Record a refusal for the current identity so interactive updates do not repeat an invalid or over-budget decode. Do not record a cancelled decode.

Closing the dialog, or closing the document, replaces the view's slot. A worker still running keeps the old slot and drops it with its result, releasing the reservation. A changed target releases the old reservation before the next decode. Concurrent views share the governor.
