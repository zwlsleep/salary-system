CC ?= cc
CFLAGS ?= -std=c11 -D_POSIX_C_SOURCE=200809L -DSALARY_SEPARATE -Wall -Wextra -Wpedantic
LDLIBS ?= -lm
SRCS := main.c calc.c storage.c employee.c month.c report.c ui.c menu.c
HEADERS := salary.h ui.h
TARGET ?= salary

.PHONY: all check clean

all: $(TARGET)

$(TARGET): $(SRCS) $(HEADERS)
	$(CC) $(CFLAGS) -o $@ $(SRCS) $(LDLIBS)

check: $(TARGET)
	printf '0\n' | ./$(TARGET)

clean:
	rm -f -- $(TARGET) *.o
