"""Register the rgos video driver in a RetroArch source tree (argv[1])."""
import os, sys
root = sys.argv[1]
def sub(path, a, b):
    path = os.path.join(root, path)
    with open(path) as f:
        s = f.read()
    if s.count(a) != 1:
        sys.exit(f"patch_retroarch: anchor not found exactly once in {path}: {a!r}")
    with open(path, "w") as f:
        f.write(s.replace(a, b))
sub("Makefile.common", "ifneq ($(findstring FPGA,$(OS)),)\n   OBJ += gfx/drivers/fpga_gfx.o",
    "OBJ += gfx/drivers/rgos_gfx.o\nDEFINES += -DHAVE_RGOSFB\n\nifneq ($(findstring FPGA,$(OS)),)\n   OBJ += gfx/drivers/fpga_gfx.o")
sub("gfx/video_driver.h", "extern video_driver_t video_fpga;", "extern video_driver_t video_fpga;\nextern video_driver_t video_rgos;")
sub("gfx/video_driver.c", "#ifdef HAVE_FPGA\n   &video_fpga,", "#ifdef HAVE_RGOSFB\n   &video_rgos,\n#endif\n#ifdef HAVE_FPGA\n   &video_fpga,")
