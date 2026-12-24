NAME=run_Arducam_Demo
CC=gcc
CXX=g++
CFLAGS=-Wall -pthread 
CXXFLAGS=-Wall -pthread 
ODIR=obj
SDIR=src

_DEPS=ArduCAM.h bcm283x_board_driver.h sccb_bus.h ov2640_regs.h ov5640_regs.h ov5642_regs.h intelligence.h
DEPS=$(patsubst %,$(SDIR)/%,$(_DEPS))

_OBJ=ArducamDemo.o ArduCAM.o bcm283x_board_driver.o sccb_bus.o intelligence.o
OBJ=$(patsubst %,$(ODIR)/%,$(_OBJ))

# Compile C source files
$(ODIR)/%.o: $(SDIR)/%.c $(DEPS)
	@mkdir -p $(@D)
	$(CC) -c -o $@ $< $(CFLAGS)

# Compile C++ source files
$(ODIR)/%.o: $(SDIR)/%.cpp $(DEPS)
	@mkdir -p $(@D)
	$(CXX) -c -o $@ $< $(CXXFLAGS) `pkg-config --cflags opencv4`

# Link final binary (use g++)
$(NAME): $(OBJ)
	$(CXX) -o $@ $^ $(CXXFLAGS) `pkg-config --libs opencv4`

.PHONY: run
run: $(NAME)
	sudo ./$(NAME)

.PHONY: clean
clean:
	rm -f $(NAME) $(ODIR)/*.o
