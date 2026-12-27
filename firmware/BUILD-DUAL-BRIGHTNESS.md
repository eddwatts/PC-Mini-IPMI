# Build the PLED + Scarab dual-brightness source (ESP32-S3)

Install Arduino CLI and Espressif **esp32** core **3.3.12** first. From a Windows PowerShell terminal in this folder:

```powershell
arduino-cli core update-index --additional-urls https://espressif.github.io/arduino-esp32/package_esp32_index.json
arduino-cli core install esp32:esp32@3.3.12 --additional-urls https://espressif.github.io/arduino-esp32/package_esp32_index.json
arduino-cli compile --fqbn "esp32:esp32:esp32s3:CDCOnBoot=cdc,USBMode=hwcdc,FlashSize=4M,FlashMode=dio,PartitionScheme=no_fs" --warnings all --output-dir build MiniIPMIMatter
```

For subsequent builds, only the final `arduino-cli compile` command is needed. The compiled application (`build/MiniIPMIMatter.ino.bin`) is a **new** build; the pre-existing v0.3.6 firmware files in `firmware/` are **not** updated. For a first physical flash (not OTA), identify your serial port, then:

```powershell
arduino-cli upload -p COM5 --fqbn "esp32:esp32:esp32s3:CDCOnBoot=cdc,USBMode=hwcdc,FlashSize=4M,FlashMode=dio,PartitionScheme=no_fs" --input-dir build MiniIPMIMatter
```

Replace `COM5` with the actual USB COM port. **Do not** use the upload command on a working remote machine without checking wiring and recovery procedures. The existing v0.3.6 `.bin` files are not this revision. The source is tested with native feedback tests but has not been compiled or hardware-tested in this environment.
