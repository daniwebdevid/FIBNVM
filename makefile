# --- 1. CONFIGURATION ---

# Compiler and Flags
CC = gcc
CFLAGS = -Wall -Wextra -std=c99 -I./include
LDFLAGS = 
LIBS = 

# Directories
SRC_DIR = src
CORE_DIR = $(SRC_DIR)/core
IMPL_DIR = $(SRC_DIR)/impl
RUNTIME_DIR = $(SRC_DIR)/runtime
BIN_DIR = /usr/local/bin
MAN_DIR = /usr/local/share/man/man1

# Source Files
CORE_SRCS = $(CORE_DIR)/main.c $(CORE_DIR)/cli.c
IMPL_SRCS = $(IMPL_DIR)/system_utils.c $(IMPL_DIR)/process.c
RUNTIME_SRCS = $(RUNTIME_DIR)/node_build.c $(RUNTIME_DIR)/bun_build.c


# Combine all source files
SRCS = $(CORE_SRCS) $(IMPL_SRCS)

# Object Files (will be placed in the current directory for simplicity)
OBJS = $(SRCS:.c=.o)
TARGET = fibnvm


# --- 2. BUILD TARGETS ---

# Default target: build the executable
all: $(TARGET)

$(TARGET): $(OBJS)
	@echo "LNK: $^"
	$(CC) $(LDFLAGS) $^ -o $@ $(LIBS)
	@echo "✅ Build Complete: $(TARGET)"

# Generic rule for compiling .c files into .o files
%.o: %.c
	@echo "CC: $<"
	$(CC) $(CFLAGS) -c $< -o $@


# --- 3. CLEANUP ---

.PHONY: clean
clean:
	@echo "Cleaning intermediate object files..."
	rm -f $(OBJS) $(CORE_DIR)/*.o $(IMPL_DIR)/*.o
	@echo "Cleaning target executable..."
	rm -f $(TARGET)
	@echo "Cleanup Complete."


# --- 4. INSTALLATION ---

.PHONY: install
install: all
	@echo "--- Installing FIBNVM ---"
	# 1. Install the main executable
	install -m 755 $(TARGET) $(BIN_DIR)
	@echo "Installed executable to $(BIN_DIR)/$(TARGET)"
	
	# 2. Install the man page
	install -m 644 doc/fibnvm.1 $(MAN_DIR)
	@echo "Installed man page to $(MAN_DIR)/fibnvm.1"
	
	# 3. Create necessary installation directories if they don't exist
	# (INSTALL_DIR: /usr/local/fibnvm, CONFIG_DIR: /etc/fibnvm)
	@mkdir -p /usr/local/fibnvm
	@mkdir -p /etc/fibnvm
	@echo "Created FIBNVM directories."
	@echo "✅ Installation Complete. Run 'sudo fibnvm help'."


# --- 5. UNINSTALLATION ---

.PHONY: uninstall
uninstall:
	@echo "--- Uninstalling FIBNVM ---"
	# 1. Remove the executable
	rm -f $(BIN_DIR)/$(TARGET)
	@echo "Removed executable: $(BIN_DIR)/$(TARGET)"
	
	# 2. Remove the man page
	rm -f $(MAN_DIR)/fibnvm.1
	@echo "Removed man page: $(MAN_DIR)/fibnvm.1"

	# Note: We do NOT remove /usr/local/fibnvm or /etc/fibnvm
	# as they contain user data (installed runtimes and config).
	@echo "⚠️ WARNING: Runtime data in /usr/local/fibnvm and config in /etc/fibnvm"
	@echo "⚠️ have been left intact. Delete them manually if needed."
	@echo "✅ Uninstallation Complete."