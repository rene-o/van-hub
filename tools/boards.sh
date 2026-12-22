# Board settings for the ESP32-S3 Super Mini (4 MB flash, 2 MB PSRAM). Flash layout: firmware/van_hub/partitions.csv
FQBN="esp32:esp32:esp32s3:CDCOnBoot=cdc,FlashSize=4M,PartitionScheme=custom,PSRAM=enabled,USBMode=hwcdc"
APP_MAX=1769472   # one app slot in partitions.csv (0x1B0000)
BIN=build/van_hub/van_hub.ino.bin
export PATH="$PATH:$HOME/.local/bin:$PWD/.bin"
