# Test plan

| Scenario | Steps | Expected result | Coverage |
| --- | --- | --- | --- |
| `mcp_discover` | Probe discovery with metadata | Identity, all supported revisions newest first, instructions, capabilities and cache hints | `pictura-mcp::stateless_discovery` |
| `mcp_inline` | Call directly, refuse another call, list tools | Arguments only, complete results and cacheable catalogue | `pictura-mcp::inline_tools` |
| `mcp_metadata` | Probe without metadata, send incomplete modern fields and invalid metadata types, then vary version and capabilities | Invalid params or unsupported version listing both eras with no dispatch | `pictura-mcp::invalid_modern_metadata` |
| `mcp_both` | Interleave handshake, ping and tool lists | Legacy negotiation and shape preserved, removed methods unknown in modern mode | `pictura-mcp::mixed_protocols` |
