Import("env")
import os

def merge_bin(source, target, env):
    build_dir = env.subst("$BUILD_DIR")
    esptool_bin = os.path.join(env.PioPlatform().get_package_dir("tool-esptool"), "esptool")
    
    cmd = (
        f'"{esptool_bin}" --chip esp32s3 merge-bin -o merged-flash.bin '
        f'--flash-mode dio --flash-freq 80m --flash-size 16MB '
        f'0x0 bootloader.bin 0x8000 partitions.bin 0x10000 firmware.bin'
    )
    
    print("Merging binaries into merged-flash.bin for Wokwi...")
    env.Execute(f'cd "{build_dir}" && {cmd}')

env.AddPostAction("$BUILD_DIR/${PROGNAME}.bin", merge_bin)
