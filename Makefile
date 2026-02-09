//Bee Bencze

CC = gcc

CFLAGS = -g -Wall -Wextra -Wshadow -Wunreachable-code -Wredundant-decls\
		 -Wmissing-declarations -Wold-style-definition -Wmissing-prototypes\
		 -Wdeclaration-after-statement -Wno-return-local-addr\
		 -Wunsafe-loop-optimizations -Wuninitialized -Werror

LFLAGS = -lz

PROG1 = tarasaur


PROG1SRCS = $(PROG1).c
PROG1OBJS = $(PROG1).o


TARGETS = $(PROG1) 


all: $(PROG1) $(PROG1OBJS)

$(PROG1): $(PROG1OBJS)
	$(CC) $(PROG1OBJS) -o $(@) $(LFLAGS)

$(PROG1OBJS): $(PROG1SRCS)
	$(CC) $(CFLAGS) -c $<


clean:
	rm -f $(OBJS) $(TARGETS) *.tar.gz *.o *~ \#*\#

.PHONY: all clean

tar:
	tar cvfa tarasaur
	
	${LOGNAME}.tar.gz *.[ch] [mM]akefile