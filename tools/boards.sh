# Board settings; use:  board_settings supermini|tdisplay
#   supermini = ESP32-S3 Super Mini (4 MB flash, 2 MB PSRAM), no screen
#   tdisplay  = LilyGO T-Display S3 (16 MB flash, 8 MB PSRAM), with screen
export PATH="$PATH:$HOME/.local/bin:$PWD/.bin"
board_settings() {
  BOARD=$1; EXTRA=()
  case "$BOARD" in
    supermini) FQBN="esp32:esp32:esp32s3:CDCOnBoot=cdc,FlashSize=4M,PartitionScheme=custom,PSRAM=enabled,USBMode=hwcdc"; PART=partitions-4mb.csv; APP_MAX=1769472 ;;
    tdisplay)  FQBN="esp32:esp32:lilygo_t_display_s3:CDCOnBoot=cdc,PartitionScheme=app3M_fat9M_16MB,USBMode=hwcdc"; PART=partitions-16mb.csv; APP_MAX=3145728
      EXTRA=(--build-property build.defines=-DBOARD_HAS_PSRAM) ;;  # missing in the core's definition of this board
    *) echo "board must be supermini or tdisplay" >&2; return 1 ;;
  esac
  OUT=build/$BOARD; BIN=$OUT/van_hub-$BOARD.bin
}
