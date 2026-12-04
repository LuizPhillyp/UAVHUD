CXX ?= g++
CXXFLAGS ?= -std=c++17 -O2 -Wall -Wextra
MAVLINK_DIR ?= third_party/mavlink

PACKAGES := Qt6Gui Qt6OpenGL Qt6Qml Qt6Quick Qt6Network Qt6SerialPort \
            gstreamer-1.0 gstreamer-app-1.0 gstreamer-video-1.0

QT_LIBEXECDIR := $(shell pkg-config --variable=libexecdir Qt6Core 2>/dev/null)
MOC ?= $(if $(QT_LIBEXECDIR),$(QT_LIBEXECDIR)/moc,/usr/lib/qt6/libexec/moc)
CPPFLAGS += -Isrc -isystem $(MAVLINK_DIR) $(shell pkg-config --cflags $(PACKAGES) 2>/dev/null)
LDLIBS += $(shell pkg-config --libs $(PACKAGES) 2>/dev/null)

SOURCES := $(shell find src -name '*.cpp' | sort)
HEADERS := $(shell find src -name '*.h' | sort)
MOC_HEADERS := $(shell grep -l 'Q_OBJECT' $(HEADERS))
OBJECTS := $(patsubst src/%.cpp,build/%.o,$(SOURCES))
MOC_OBJECTS := $(patsubst src/%.h,build/%.moc.o,$(MOC_HEADERS))

.SECONDARY: $(MOC_OBJECTS:.o=.cpp)

.PHONY: all clean check-deps test
all: uavhud

check-deps:
	@pkg-config --exists $(PACKAGES) || { echo 'Missing Qt 6 or GStreamer development packages. See README.md.' >&2; exit 1; }
	@test -x "$(MOC)" || { echo 'Qt 6 moc not found; set MOC=/path/to/moc.' >&2; exit 1; }

uavhud: $(OBJECTS) $(MOC_OBJECTS) | check-deps
	$(CXX) $(LDFLAGS) $^ $(LDLIBS) -o $@

build/%.o: src/%.cpp | check-deps
	@mkdir -p $(@D)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -fPIC -MMD -MP -c $< -o $@

build/%.moc.cpp: src/%.h | check-deps
	@mkdir -p $(@D)
	$(MOC) $(filter -I% -D%,$(CPPFLAGS)) -I$(MAVLINK_DIR) $< -o $@

build/%.moc.o: build/%.moc.cpp | check-deps
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -fPIC -MMD -MP -c $< -o $@

build/test_hud.o: tests/test_hud.cpp | check-deps
	@mkdir -p $(@D)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -fPIC -MMD -MP -c $< -o $@

build/test_hud: build/test_hud.o build/hud/hud.o build/hud/hud.moc.o build/telemetry/telemetry.o build/telemetry/telemetry.moc.o
	$(CXX) $(LDFLAGS) $^ $(LDLIBS) -o $@

test: build/test_hud
	QT_QPA_PLATFORM=offscreen ./build/test_hud

clean:
	rm -rf build uavhud

-include $(OBJECTS:.o=.d) $(MOC_OBJECTS:.o=.d) build/test_hud.d
