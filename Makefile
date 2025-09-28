CXX      := g++
CXXFLAGS := -std=c++17 -Wall -Wextra -O2 -pthread -m64 -I/usr/local/include -I.
LDFLAGS  := -L/usr/local/lib -Wl,-rpath,/usr/local/lib
LIBS     := -lGui -lCore -lImt -lRIO -lNet -lHist -lGraf -lGraf3d -lGpad \
            -lROOTVecOps -lTree -lTreePlayer -lRint -lPostscript -lMatrix \
            -lPhysics -lMathCore -lThread -lMultiProc -lROOTDataFrame \
            -lEve -lGeom -lGed -lRGL -pthread -lm -ldl -rdynamic

OBJS := app.o tigerHit.o dict.o

all: app

app: $(OBJS)
	$(CXX) $(CXXFLAGS) -o $@ $(OBJS) $(LDFLAGS) $(LIBS)

app.o: app.cpp tigerHit.h tiger.h
	$(CXX) $(CXXFLAGS) -c app.cpp -o app.o

tigerHit.o: tigerHit.cpp tigerHit.h
	$(CXX) $(CXXFLAGS) -c tigerHit.cpp -o tigerHit.o

dict.cxx: tigerHit.h LinkDef.h
	rootcling -f dict.cxx -c tigerHit.h LinkDef.h

dict.o: dict.cxx
	$(CXX) $(CXXFLAGS) -c dict.cxx -o dict.o

clean:
	rm -f app *.o dict.cxx *.pcm
