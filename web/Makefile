# Builds the game for the browser into web/dist. Needs Emscripten (brew install emscripten, or https://emscripten.org).
#   make -C web -j8            the finished page
#   make -C web -j8 DEBUG=1    with checks and names, slower
# Then: python3 -m http.server -b 127.0.0.1 -d web/dist/release 8123   and open http://localhost:8123
# The page contains nothing of the game itself. Each player chooses a game file, which stays in the browser.
ROOT := ..
KIND := $(if $(DEBUG),debug,release)
OBJ := .obj/$(KIND)
DIST := dist/$(KIND)
OPT := $(if $(DEBUG),-O1 -g2,-O3)
FLAGS := $(OPT) -msimd128 -I$(ROOT) -sUSE_SDL=2 -DSYSTEM_VOLUME_MIXER_AVAILABLE=0 -w -MMD -MP
# dev.c and first_start.c start other programs, which a page cannot
SRCS := $(filter-out %/dev.c %/first_start.c,$(wildcard $(ROOT)/src/*.c $(ROOT)/snes/*.c $(ROOT)/hd2d/*.c $(ROOT)/hd2d/*.cpp)) $(ROOT)/third_party/opus-1.3.1-stripped/opus_decoder_amalgam.c
OBJS := $(patsubst $(ROOT)/%,$(OBJ)/%.o,$(SRCS))
LINK := $(OPT) $(if $(DEBUG),-sASSERTIONS=1 -sGL_ASSERTIONS=1) -sUSE_SDL=2 -sMIN_WEBGL_VERSION=2 -sMAX_WEBGL_VERSION=2 \
  -sALLOW_MEMORY_GROWTH=1 -sINITIAL_MEMORY=134217728 -sSTACK_SIZE=2097152 -sMODULARIZE=1 -sEXPORT_NAME=Zelda3 -sEXPORT_ES6=1 \
  -sINVOKE_RUN=0 -sEXIT_RUNTIME=0 -sENVIRONMENT=web -lidbfs.js -sEXPORTED_RUNTIME_METHODS=FS,IDBFS,callMain -sEXPORTED_FUNCTIONS=_main

page: $(DIST)/engine/zelda3.js
	cp page/* engine.ini $(DIST)/
	@mkdir -p $(DIST)/assets $(DIST)/other
	cp $(ROOT)/assets/*.py $(ROOT)/assets/palette_usage.bin $(DIST)/assets/
	cp $(ROOT)/other/3x5_font.png $(DIST)/other/
	cd $(DIST)/assets && python3 -c "import json, glob; json.dump(sorted(glob.glob('*.py')) + ['palette_usage.bin'], open('list.json', 'w'))"
$(DIST)/engine/zelda3.js: $(OBJS)
	@mkdir -p $(@D)
	em++ $(LINK) $^ -o $@
$(OBJ)/%.c.o: $(ROOT)/%.c
	@mkdir -p $(@D)
	@echo $<; emcc -c $(FLAGS) $< -o $@
$(OBJ)/%.cpp.o: $(ROOT)/%.cpp
	@mkdir -p $(@D)
	@echo $<; emcc -std=c++17 -c $(FLAGS) $< -o $@
clean:
	rm -rf .obj dist
.PHONY: page clean
-include $(OBJS:.o=.d)
