.DEFAULT_GOAL=all

CC=gcc -std=c2x
CFLAGS=-Wall -Wextra -Werror
CLIBS=-Llibk -lk
DEBUG=-ggdb -fsanitize=address,undefined

PROG_NAME=interm
PROG=bin/$(PROG_NAME)

LIB_INCD=libk/incl
INCD=incl/interm
INCF=
INCL=$(patsubst %, $(INCD)/%, $(INCF))
IFLAGS=-I$(INCD) $(addprefix -I, $(LIB_INCD))

SRCD=srcs
SRCF= \
	app_main.c \
	$(addprefix core/, \
		core.c \
		terminal_mode.c \
	)
SRCS=$(patsubst %, $(SRCD)/%, $(SRCF))

OBJD=bin
OBJF=$(SRCF:.c=.o)
OBJS=$(patsubst %, $(OBJD)/%, $(OBJF))



$(OBJD)/%.o: $(SRCD)/%.c
	$(CC) $(DEBUG) $(CFLAGS) $(IFLAGS) -c $< -o $@

$(PROG): $(OBJS)
	make -sC libk
	$(CC) $(DEBUG) $(OBJS) $(CLIBS) -o $@

all: $(PROG)

init:
	@echo -en "\e[1mIntialising project...\e[0m"
	@mkdir -p $(dir $(OBJS))
	@echo -e " \e[1;32m[ DONE ]\e[0m"

clean:
	rm -f $(OBJS)

fclean: clean
	rm -f bin/$(PROG)
	make -sC libk fclean

re: fclean all

.PHONY: all init clean fclean re
