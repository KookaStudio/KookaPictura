# Design: brush-picker-sections

A header is a grid item as wide as the view, so it takes a row of its own and the
picker keeps one list. It carries preset index -1, which the rest of the picker
already treats as no brush.

The section is recorded when a `.abr` file is read, because its name exists only
then. Brushes imported by an earlier build have no record and list under My
Brushes. Collapsed sections last for the session. Creating and renaming sections
stays out of scope, so New Brush Group… remains disabled.
