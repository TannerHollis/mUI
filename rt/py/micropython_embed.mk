# Generates the MicroPython package that the runtime embeds. Run it from this
# folder with GNU make, Python 3, and a C compiler:
#
#   make -f micropython_embed.mk
#
# The result is the folder micropython_embed. Build its .c files into your
# project. CMake does this for you when you set MGUI_RT_PYTHON=ON.
MICROPYTHON_TOP = ../../third_party/micropython

include $(MICROPYTHON_TOP)/ports/embed/embed.mk
