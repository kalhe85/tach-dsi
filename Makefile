# Tách! — máy ảnh sáng tạo cho Nintendo DSi (cần BlocksDS >= 1.10)
BLOCKSDS	?= /opt/blocksds/core

NAME		:= tach
GAME_TITLE	:= Tach!
GAME_SUBTITLE	:= May anh sang tao cho DSi
GAME_AUTHOR	:= homebrew
GAME_ICON	:= assets/icon.gif

SOURCEDIRS	:= source
# Biên dịch toàn bộ bằng lệnh ARM (không Thumb) vì xử lý ảnh nặng phép nhân.
override ARCH	:= -marm -mcpu=arm946e-s+nofp

include $(BLOCKSDS)/sys/default_makefiles/rom_arm9/Makefile
