CC ?= cc
CFLAGS ?= -std=c11 -D_POSIX_C_SOURCE=200809L -DSALARY_SEPARATE -Wall -Wextra -Wpedantic
LDLIBS ?= -lm
SRCS := main.c calc.c storage.c employee.c month.c report.c ui.c menu.c
WEB_SRCS := web_main.c calc.c storage.c employee.c month.c report.c ui.c menu.c
HEADERS := salary.h ui.h
TARGET ?= salary
WEB_TARGET ?= salary-web
ifeq ($(OS),Windows_NT)
WEB_LIBS ?= -lws2_32
else
WEB_LIBS ?=
endif

.PHONY: all web check clean

all: $(TARGET)

$(TARGET): $(SRCS) $(HEADERS)
	$(CC) $(CFLAGS) -o $@ $(SRCS) $(LDLIBS)

web: $(WEB_TARGET)

$(WEB_TARGET): $(WEB_SRCS) $(HEADERS)
	$(CC) $(CFLAGS) -o $@ $(WEB_SRCS) $(WEB_LIBS) $(LDLIBS)

check: $(TARGET)
	printf '0\n' | ./$(TARGET)

clean:
	rm -f -- $(TARGET) $(WEB_TARGET) *.o
