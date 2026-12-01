all: test.exe

CFLAGS  = -MMD -Wall
SRCS	= $(wildcard *.c)
OBJS	= $(SRCS:.c=.o)
DEPS	= $(SRCS:.c=.d)

test.exe: $(OBJS)
	gcc -o $@ $(OBJS)

clean: 
	$(RM) $(OBJS) $(DEPS)

-include $(DEPS)
