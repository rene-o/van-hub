"""Build on a Google Colab runtime (much faster than a small computer). The source holds no secrets.
Upload /van_hub_src.tgz (tar of the repository without build/ and .git/), then on the runtime:
  python3 /colab_build.py setup                 once per runtime, about 5 minutes
  python3 /colab_build.py supermini|tdisplay    results in /out"""
import os, shutil, subprocess, sys
sh = lambda c: subprocess.run(['bash', '-c', c])
if sys.argv[1] == 'setup':
    r = sh('''set -e; export PATH=$PATH:/usr/local/bin
curl -fsSL https://raw.githubusercontent.com/arduino/arduino-cli/master/install.sh | BINDIR=/usr/local/bin sh
arduino-cli config init --overwrite; arduino-cli config add board_manager.additional_urls https://espressif.github.io/arduino-esp32/package_esp32_index.json
arduino-cli core update-index; arduino-cli core install esp32:esp32@3.3.11; arduino-cli lib update-index; arduino-cli lib install NimBLE-Arduino@2.3.9''')
else:
    b = sys.argv[1]
    sh('mkdir -p /root/vh /out && cd /root/vh && rm -rf firmware tools tests sim assets && tar xzf /van_hub_src.tgz')
    r = sh(f'cd /root/vh && SKIP_TESTS=1 tools/build.sh {b} && cp build/{b}/van_hub-{b}.bin /out/ && cp build/{b}/van_hub.ino.bootloader.bin /out/{b}-bootloader.bin && cp build/{b}/van_hub.ino.partitions.bin /out/{b}-partitions.bin && gzip -c build/{b}/van_hub.ino.elf > /out/{b}.elf.gz')
print('EXIT', r.returncode)
