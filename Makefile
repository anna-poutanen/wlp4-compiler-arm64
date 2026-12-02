CXX = g++
CXXFLAGS = -std=c++17 -O2

PROGRAMS = wlp4scan wlp4parse wlp4type wlp4gen

all: $(PROGRAMS)

%: src/%.cc
	$(CXX) $(CXXFLAGS) -o $@ $<

clean:
	rm -f $(PROGRAMS)
