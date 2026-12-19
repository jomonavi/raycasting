DEMOS = 1-basic 2-textures 3-texture-scaling-collision 4-floor-casting 5-panoramic-background 6-ceiling-casting 7-vertical-motion 8-walls 9-sprites
ENGINE = $(wildcard ../engine/*.c)
PLATFORM = $(wildcard ../platform/*.c)

.PHONY: all clean $(DEMOS)

all: $(DEMOS)

$(DEMOS):
	gcc -Wall -std=c99 -I../engine -I../platform -I../assets/maps $(ENGINE) $(PLATFORM) $(wildcard $@/*.c) $(shell sdl2-config --cflags --libs) -o $@/$@;

clean:
	rm -f $(foreach d,$(DEMOS),$(d)/$(d));
