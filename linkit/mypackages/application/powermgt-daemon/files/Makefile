INCLUDES += -I./inc/  #-I./../ocminterface/inc/ -I./../switchinterface/inc/ -I./../otdrinterface/inc/

TEST_BINDIR = bin

OBJDIR = .obj

TEST_BIN = $(TEST_BINDIR)/powermgt-daemon

LIB = -lmraa -llog-maker -lpthread -lm

SRCS = powermgt_daemon.c power_serial.c power_i2c.c

TEST_OBJS = $(SRCS:%.c=$(OBJDIR)/%.o)
.PRECIOUS: $(OBJDIR)/%.o


all: clean directories $(TEST_BIN)

$(TEST_BIN) : $(TEST_OBJS)
	$(CC) $(LDFLAGS) -std=gnu99 $(INCLUDES) $(TEST_OBJS) $(LIB) -o $@

$(OBJDIR)/%.o : src/%.c
	@[ -d $$(dirname $@) ] || \
                (mkdir -p $$(dirname $@))
	$(CC) -std=gnu99 $(CFLAGS) $(INCLUDES) -c $^ -o $@

directories:
	@[ -d $(TEST_BINDIR) ] || \
                (mkdir -p $(TEST_BINDIR))

clean:
	rm -rf .obj/
	rm -rf bin/

#install:
#	    echo

