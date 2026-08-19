CXX := g++
CXXFLAGS := -std=c++11 -O2 -I./src

SRCDIR := src
TESTDIR := test

TEST_EXE := test-CanBusBuffer

SRCS := $(SRCDIR)/IsoTpBuffer.cpp \
        $(TESTDIR)/test-CanBusBuffer.cpp \
        $(TESTDIR)/CanBusSenderFramePrinter.cpp \
        $(TESTDIR)/CanBusSenderFrameForwarder.cpp

UNIT_SRCS := $(SRCDIR)/IsoTpBuffer.cpp \
            $(TESTDIR)/test-unit.cpp \
            $(TESTDIR)/CanBusSenderFrameForwarder.cpp

all: $(TEST_EXE) unit-tests

$(TEST_EXE): $(SRCS)
	$(CXX) $(CXXFLAGS) -o $@ $^

unit-tests: $(UNIT_SRCS)
	$(CXX) $(CXXFLAGS) -o unit-tests $^

clean:
	rm -f $(TEST_EXE) unit-tests

.PHONY: all clean
