PROJECT_NAME = N64FlashcartMenu

.DEFAULT_GOAL := all

SOURCE_DIR = src
ASSETS_DIR = assets
FILESYSTEM_DIR = filesystem
BUILD_DIR = build
OUTPUT_DIR = output

MENU_VERSION ?= "Preview release"
BUILD_TIMESTAMP = "$(shell TZ='UTC' date "+%Y-%m-%d %H:%M:%S %:z")"

include $(N64_INST)/include/n64.mk

N64_ROM_SAVETYPE = none
N64_ROM_RTC = 1
N64_ROM_REGIONFREE = 1
N64_ROM_REGION = E

N64_CFLAGS += -iquote $(SOURCE_DIR) -iquote $(ASSETS_DIR) -I $(SOURCE_DIR)/libs -isystem $(SOURCE_DIR)/libs/miniz -flto=auto $(FLAGS)

SRCS = \
	main.c \
	boot/boot.c \
	boot/cheats.c \
	boot/cic.c \
	boot/reboot.S \
	flashcart/64drive/64drive_ll.c \
	flashcart/64drive/64drive.c \
	flashcart/flashcart_utils.c \
	flashcart/ed64/ed64_proseries.c \
	flashcart/ed64/ed64_vseries.c \
	flashcart/ed64/ed64_vseries_ll.c \
	flashcart/ed64/ed64_xseries.c \
	flashcart/ed64/ed64_xseries_ll.c \
	flashcart/ed64/ed64_pseudo_state.c \
	flashcart/flashcart.c \
	flashcart/sc64/sc64_ll.c \
	flashcart/sc64/sc64.c \
	libs/libspng/spng/spng.c \
	libs/miniz/miniz_tdef.c \
	libs/miniz/miniz_tinfl.c \
	libs/miniz/miniz_zip.c \
	libs/miniz/miniz.c \
	menu/ini_parser.c \
	menu/actions.c \
	menu/audio_player.c \
	menu/bookkeeping.c \
	menu/collections.c \
	menu/nextui_palette.c \
	menu/cart_load.c \
	menu/datel_codes.c \
	menu/disk_info.c \
	menu/fonts.c \
	menu/hdmi.c \
	menu/id3_parser.c \
	menu/jpeg_decoder.c \
	menu/menu.c \
	menu/path.c \
	menu/png_decoder.c \
	menu/rom_game_db.c \
	menu/rom_info.c \
	menu/settings.c \
	menu/sound.c \
	menu/zip_entry_count.c \
	menu/ui_components/background.c \
	menu/ui_components/boxart.c \
	menu/ui_components/browser_art.c \
	menu/ui_components/common.c \
	menu/ui_components/context_menu.c \
	menu/ui_components/file_info.c \
	menu/ui_components/file_list.c \
	menu/ui_components/image_cache.c \
	menu/ui_components/nextui.c \
	menu/ui_components/tabs.c \
	menu/ui_components/theme.c \
	menu/usb_comm.c \
	menu/views/browser.c \
	menu/views/collections.c \
	menu/views/credits.c \
	menu/views/nextui_colors.c \
	menu/views/nextui_color_editor.c \
	menu/views/nextui_palette_view.c \
	menu/views/datel_code_editor.c \
	menu/views/error.c \
	menu/views/extract_file.c \
	menu/views/fault.c \
	menu/views/file_info.c \
	menu/views/history_favorites.c \
	menu/views/image_viewer.c \
	menu/views/text_viewer.c \
	menu/views/load_disk.c \
	menu/views/load_emulator.c \
	menu/views/load_rom.c \
	menu/views/music_player.c \
	menu/views/startup.c \
	menu/views/system_info.c \
	menu/views/settings_editor.c \
	menu/views/rtc.c \
	menu/views/flashcart_info.c \
	menu/views/cpakfs_manager.c \
	menu/views/cpak_dump_info.c \
	menu/views/cpak_note_dump_info.c \
	utils/cpakfs_utils.c \
	utils/fs.c \
	utils/utf_converter.c \

FONTS = \
	Firple-Bold.ttf

NEXTUI_FONT_SIZES = 32 24 20 16
NEXTUI_FONTS = $(foreach size,$(NEXTUI_FONT_SIZES),$(FILESYSTEM_DIR)/BPreplayBold-$(size).font64)

IMAGES = \
	pill_cap_60.png \
	pill_cap_40.png \
	btn_circle_40.png \
	folder_icon.png \
	panel_corner_16.png \
	icon_players.png \
	icon_save.png \
	icon_region.png \
	icon_expansion.png \
	icon_rumble.png \
	icon_tpak.png \
	icon_cheats.png \
	icon_patches.png \
	icon_gamepak.png

SOUNDS_WAV = \
	cursorsound.wav \
	back.wav \
	bgm.wav \
	enter.wav \
	error.wav \
	settings.wav

SOUNDS_XM ?=

OBJS = $(addprefix $(BUILD_DIR)/, $(addsuffix .o,$(basename $(SRCS))))
MINIZ_OBJS = $(filter $(BUILD_DIR)/libs/miniz/%.o,$(OBJS))
SPNG_OBJS = $(filter $(BUILD_DIR)/libs/libspng/%.o,$(OBJS))
DEPS = $(OBJS:.o=.d)

FILESYSTEM = \
	$(addprefix $(FILESYSTEM_DIR)/, $(notdir $(FONTS:%.ttf=%.font64))) \
	$(NEXTUI_FONTS) \
	$(addprefix $(FILESYSTEM_DIR)/, $(notdir $(SOUNDS_WAV:%.wav=%.wav64))) \
	$(addprefix $(FILESYSTEM_DIR)/, $(notdir $(SOUNDS_XM:%.xm=%.xm64))) \
	$(addprefix $(FILESYSTEM_DIR)/, $(notdir $(IMAGES:%.png=%.sprite)))

$(MINIZ_OBJS): N64_CFLAGS+=-Wno-unused-function -fcompare-debug-second
$(SPNG_OBJS): N64_CFLAGS+=-DSPNG_USE_MINIZ -fcompare-debug-second
$(FILESYSTEM_DIR)/Firple-Bold.font64: MKFONT_FLAGS+=--compress 1 --outline 1 --size 15 --charset $(ASSETS_DIR)/fonts/charset.txt --ellipsis 2026,1
MKFONT_FLAGS_NEXTUI = --compress 1 --charset $(ASSETS_DIR)/fonts/charset-nextui.txt --ellipsis 2026,1
$(FILESYSTEM_DIR)/pill_cap_60.sprite $(FILESYSTEM_DIR)/pill_cap_40.sprite $(FILESYSTEM_DIR)/btn_circle_40.sprite $(FILESYSTEM_DIR)/folder_icon.sprite $(FILESYSTEM_DIR)/panel_corner_16.sprite $(FILESYSTEM_DIR)/icon_players.sprite $(FILESYSTEM_DIR)/icon_save.sprite $(FILESYSTEM_DIR)/icon_region.sprite $(FILESYSTEM_DIR)/icon_expansion.sprite $(FILESYSTEM_DIR)/icon_rumble.sprite $(FILESYSTEM_DIR)/icon_tpak.sprite $(FILESYSTEM_DIR)/icon_cheats.sprite $(FILESYSTEM_DIR)/icon_patches.sprite $(FILESYSTEM_DIR)/icon_gamepak.sprite: MKSPRITE_FLAGS=--format IA16
$(FILESYSTEM_DIR)/%.wav64: AUDIOCONV_FLAGS=--wav-compress 1

$(@info $(shell mkdir -p ./$(FILESYSTEM_DIR) &> /dev/null))

$(FILESYSTEM_DIR)/%.font64: $(ASSETS_DIR)/fonts/%.ttf
	@echo "    [FONT] $@"
	@$(N64_MKFONT) $(MKFONT_FLAGS) -o $(FILESYSTEM_DIR) "$<"

$(FILESYSTEM_DIR)/BPreplayBold-%.font64: $(ASSETS_DIR)/fonts/BPreplayBold.ttf
	@echo "    [FONT] $@"
	@mkdir -p $(BUILD_DIR)/fonts/$*
	@$(N64_MKFONT) $(MKFONT_FLAGS_NEXTUI) --size $* -o $(BUILD_DIR)/fonts/$* "$<"
	@mv $(BUILD_DIR)/fonts/$*/BPreplayBold.font64 $@

$(FILESYSTEM_DIR)/%.wav64: $(ASSETS_DIR)/sounds/%.wav
	@echo "    [AUDIO WAV] $@"
	@$(N64_AUDIOCONV) $(AUDIOCONV_FLAGS) -o $(FILESYSTEM_DIR) "$<"

$(FILESYSTEM_DIR)/%.xm64: $(ASSETS_DIR)/sounds/%.xm
	@echo "    [AUDIO XM] $@"
	@$(N64_AUDIOCONV) $(AUDIOCONV_FLAGS) -o $(FILESYSTEM_DIR) "$<"

$(FILESYSTEM_DIR)/%.sprite: $(ASSETS_DIR)/images/%.png
	@echo "    [SPRITE] $@"
	@$(N64_MKSPRITE) $(MKSPRITE_FLAGS) -o $(dir $@) "$<"

# Built-in NextUI color palettes, baked to rom:/palettes.
FILESYSTEM += nextui-palettes
nextui-palettes:
	@echo "    [PALETTES] $(FILESYSTEM_DIR)/palettes"
	@mkdir -p $(FILESYSTEM_DIR)/palettes
	@cp $(ASSETS_DIR)/palettes/*.txt $(FILESYSTEM_DIR)/palettes/
.PHONY: nextui-palettes

# Test fixture support: TEST_FS=1 bakes tests/fixtures into the ROM filesystem
# so the emulator storage fallback (rom:/) exercises the browser. TEST_THEME
# selects which config.ini variant is used (nextui by default).
ifeq ($(TEST_FS),1)
TEST_THEME ?= nextui
FILESYSTEM += test-fixtures
test-fixtures:
	@echo "    [TEST] fixtures ($(TEST_THEME))"
	@rm -rf $(FILESYSTEM_DIR)/games $(FILESYSTEM_DIR)/menu $(FILESYSTEM_DIR)/Collections $(FILESYSTEM_DIR)/.media
	@cp -R tests/fixtures/games $(FILESYSTEM_DIR)/games
	@mkdir -p $(FILESYSTEM_DIR)/menu
	@cp -R tests/fixtures/menu/metadata $(FILESYSTEM_DIR)/menu/metadata
	@cp "tests/fixtures/menu/config.$(TEST_THEME).ini" $(FILESYSTEM_DIR)/menu/config.ini
	@cp tests/fixtures/menu/history.ini $(FILESYSTEM_DIR)/menu/history.ini
	@if [ -d tests/fixtures/menu/palettes ]; then cp -R tests/fixtures/menu/palettes $(FILESYSTEM_DIR)/menu/palettes; fi
	@if [ -d tests/fixtures/Collections ]; then cp -R tests/fixtures/Collections $(FILESYSTEM_DIR)/Collections; fi
	@if [ -d tests/fixtures/.media ]; then cp -R tests/fixtures/.media $(FILESYSTEM_DIR)/.media; fi
.PHONY: test-fixtures
else
FILESYSTEM += clean-test-fixtures
clean-test-fixtures:
	@rm -rf $(FILESYSTEM_DIR)/games $(FILESYSTEM_DIR)/menu $(FILESYSTEM_DIR)/Collections $(FILESYSTEM_DIR)/.media
.PHONY: clean-test-fixtures
endif

$(BUILD_DIR)/$(PROJECT_NAME).dfs: $(FILESYSTEM)

$(BUILD_DIR)/menu/views/credits.o: .FORCE
$(BUILD_DIR)/menu/views/credits.o: FLAGS+=-DMENU_VERSION=\"$(MENU_VERSION)\" -DBUILD_TIMESTAMP=\"$(BUILD_TIMESTAMP)\"

$(BUILD_DIR)/$(PROJECT_NAME).elf: $(OBJS)

disassembly: $(BUILD_DIR)/$(PROJECT_NAME).elf
	@$(N64_OBJDUMP) -S $< > $(BUILD_DIR)/$(PROJECT_NAME).lst
.PHONY: disassembly

$(PROJECT_NAME).z64: N64_ROM_TITLE=$(PROJECT_NAME)
$(PROJECT_NAME).z64: $(BUILD_DIR)/$(PROJECT_NAME).dfs

$(@info $(shell mkdir -p ./$(OUTPUT_DIR) &> /dev/null))

$(OUTPUT_DIR)/$(PROJECT_NAME).n64: $(PROJECT_NAME).z64
	@mv $< $@

64drive: $(OUTPUT_DIR)/$(PROJECT_NAME).n64
	@cp $< $(OUTPUT_DIR)/menu.bin
.PHONY: 64drive

ed64: $(OUTPUT_DIR)/$(PROJECT_NAME).n64
	@cp $< $(OUTPUT_DIR)/OS64.v64
.PHONY: ed64

ed64-clone: $(OUTPUT_DIR)/$(PROJECT_NAME).n64
	@cp $< $(OUTPUT_DIR)/OS64P.v64
.PHONY: ed64-clone

sc64: $(OUTPUT_DIR)/$(PROJECT_NAME).n64
	@cp $< $(OUTPUT_DIR)/sc64menu.n64
.PHONY: sc64

all: $(OUTPUT_DIR)/$(PROJECT_NAME).n64 64drive ed64 ed64-clone sc64
.PHONY: all

clean:
	@rm -f ./$(FILESYSTEM)
	@find ./$(FILESYSTEM_DIR) -type d -empty -delete
	@rm -rf ./$(BUILD_DIR) ./$(OUTPUT_DIR)
.PHONY: clean

format:
	@find ./$(SOURCE_DIR) \
		-path \./$(SOURCE_DIR)/libs -prune \
		-o -iname *.c -print \
		-o -iname *.h -print \
		| xargs clang-format -i

run: $(OUTPUT_DIR)/$(PROJECT_NAME).n64
ifeq ($(OS),Windows_NT)
	./localdeploy.bat
else
	./remotedeploy.sh
endif
.PHONY: run

run-debug: $(OUTPUT_DIR)/$(PROJECT_NAME).n64
ifeq ($(OS),Windows_NT)
	./localdeploy.bat /d
else
	./remotedeploy.sh -d
endif
.PHONY: run-debug

run-debug-reboot: $(OUTPUT_DIR)/$(PROJECT_NAME).n64
ifeq ($(OS),Windows_NT)
	./localdeploy.bat /dr
else
	./remotedeploy.sh -dr
endif
.PHONY: run-debug-reboot

run-debug-upload: $(OUTPUT_DIR)/$(PROJECT_NAME).n64
ifeq ($(OS),Windows_NT)
	./localdeploy.bat /dur
else
	./remotedeploy.sh -dur
endif
.PHONY: run-debug-upload

# test:
#   TODO: run tests

.FORCE:

-include $(DEPS)
