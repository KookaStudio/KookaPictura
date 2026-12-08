# Spec Delta

## ADDED Requirements

### Requirement: Closing a status message banner

Every temporary status message banner SHALL carry a close control at its right
end. A left click on the control SHALL clear the message, whatever its timeout,
and the footer readouts SHALL return as they do when a message expires. A click
on the banner outside the control SHALL leave the message shown. The message
text SHALL NOT be painted under the control.

#### Scenario: The close control dismisses a persistent message [las_status_message_close]

- **WHEN** a status message with no timeout is shown while a document is open and the user clicks the banner's close control
- **THEN** the message clears and the magnification, size, backend, view-options, and tool-hint readouts are visible again

#### Scenario: A click beside the close control keeps the message [las_status_message_close_miss]

- **WHEN** a status message is shown and the user clicks the banner's text, away from the close control
- **THEN** the message is still shown
