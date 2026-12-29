# Shared Windows sensor service

[PC Stats Sensor Service](https://github.com/eddwatts/PC-Stats-SensorService)
is the single canonical Rust service for EmojiPad, PC Stats Display and PC Mini
IPMI. Use the [standalone releases](https://github.com/eddwatts/PC-Stats-SensorService/releases)
or current full EmojiPad Setup. Service name: `PCStatsSensorService`.
One service samples and sends telemetry to all connected supported devices.

Service 0.3.10 preserves the existing device protocol and the legacy Mini
IPMI enrolment registry namespace. You do not need to reflash firmware for
this service integration. Close serial monitors/flashers before testing USB.

The standalone installer migrates recognised legacy Rust
`EmojiPadSensorService` installations only with explicit approval. It
stages a replacement, disables/stops the old service, verifies new startup,
then deletes the old registration. It preserves configuration, registration
keys and old files and attempts rollback if startup fails. See the canonical
[installation migration guide](https://github.com/eddwatts/PC-Stats-SensorService/blob/main/installer/MIGRATION.md).
It refuses unknown paths/custom service accounts or simultaneous registrations.
Do not start two providers. Silent migration requires `/MIGRATELEGACY`.

Uninstalling current EmojiPad does not uninstall the independent service;
remove it separately only if no supported devices need it. Do not use older
installers after migration. Back up and test on Windows before public release.

Mini IPMI does not need a separate host installer in this firmware repository.
Install the shared standalone package and use its normal USB enrolment flow
if connecting a new device. Existing registered devices are retained.
