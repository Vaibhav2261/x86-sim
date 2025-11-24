#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <map>
#include <vector>
#include <algorithm>
#include <cstdint>
#include <cctype>
#include <iomanip>

class X86Simulator {
private:
    // 32-bit registers
    std::map<std::string, uint32_t> registers;
    
    // Memory (1MB)
    std::vector<uint8_t> memory;
    
    // Flags
    bool ZF = false;  // Zero flag
    bool SF = false;  // Sign flag
    bool CF = false;  // Carry flag
    bool OF = false;  // Overflow flag
    bool PF = false;  // Parity flag
    bool AF = false;  // Auxiliary flag
    
    // Labels map
    std::map<std::string, size_t> labels;
    
    // Program instructions
    std::vector<std::string> instructions;
    
    // Program counter
    size_t pc = 0;
    
    bool running = true;
    
    // Output buffer
    std::stringstream output;

public:
    X86Simulator() : memory(1048576, 0) {
        // Initialize 32-bit registers
        registers["eax"] = 0;
        registers["ebx"] = 0;
        registers["ecx"] = 0;
        registers["edx"] = 0;
        registers["esi"] = 0;
        registers["edi"] = 0;
        registers["esp"] = 0xFFFF;  // Stack pointer
        registers["ebp"] = 0;
        registers["eip"] = 0;  // Instruction pointer
        
        // Additional segment registers
        registers["cs"] = 0;   // Code segment
        registers["ds"] = 0;   // Data segment
        registers["ss"] = 0;   // Stack segment
        registers["es"] = 0;   // Extra segment
        registers["fs"] = 0;   // Extra segment
        registers["gs"] = 0;   // Extra segment
        
        // 16-bit registers (use lower 16 bits)
        registers["ax"] = 0;
        registers["bx"] = 0;
        registers["cx"] = 0;
        registers["dx"] = 0;
        registers["si"] = 0;
        registers["di"] = 0;
        registers["sp"] = 0;
        registers["bp"] = 0;
        
        // 8-bit registers (use lower 8 bits)
        registers["al"] = 0;
        registers["ah"] = 0;
        registers["bl"] = 0;
        registers["bh"] = 0;
        registers["cl"] = 0;
        registers["ch"] = 0;
        registers["dl"] = 0;
        registers["dh"] = 0;
    }
    
    std::string trim(const std::string& str) {
        size_t first = str.find_first_not_of(" \t\r\n");
        if (first == std::string::npos) return "";
        size_t last = str.find_last_not_of(" \t\r\n");
        return str.substr(first, last - first + 1);
    }
    
    std::string toLowerCase(const std::string& str) {
        std::string result = str;
        std::transform(result.begin(), result.end(), result.begin(), ::tolower);
        return result;
    }
    
    std::string removeComment(const std::string& line) {
        size_t pos = line.find(';');
        if (pos != std::string::npos) {
            return line.substr(0, pos);
        }
        return line;
    }
    
    bool loadProgram(const std::string& filename) {
        std::ifstream file(filename);
        if (!file.is_open()) {
            std::cerr << "Error: Could not open file " << filename << std::endl;
            return false;
        }
        
        std::string line;
        
        // First pass: collect labels and instructions
        while (std::getline(file, line)) {
            line = removeComment(line);
            line = trim(line);
            
            if (line.empty()) continue;
            
            // Check for label
            if (line.back() == ':') {
                std::string label = toLowerCase(line.substr(0, line.length() - 1));
                labels[label] = instructions.size();
            } else {
                instructions.push_back(line);
            }
        }
        
        return true;
    }
    
    std::vector<std::string> tokenize(const std::string& str) {
        std::vector<std::string> tokens;
        std::string temp = trim(str);
        
        if (temp.empty()) return tokens;
        
        // Find first space or tab to separate instruction from operands
        size_t spacePos = temp.find_first_of(" \t");
        
        if (spacePos == std::string::npos) {
            // No operands, just instruction
            tokens.push_back(toLowerCase(temp));
        } else {
            // Get instruction
            tokens.push_back(toLowerCase(temp.substr(0, spacePos)));
            
            // Get operands
            std::string operands = trim(temp.substr(spacePos));
            
            if (!operands.empty()) {
                size_t pos = 0;
                while (pos < operands.length()) {
                    // Skip whitespace
                    while (pos < operands.length() && (operands[pos] == ' ' || operands[pos] == '\t')) {
                        pos++;
                    }
                    if (pos >= operands.length()) break;
                    
                    size_t comma = operands.find(',', pos);
                    if (comma == std::string::npos) {
                        std::string op = trim(operands.substr(pos));
                        tokens.push_back(toLowerCase(op));
                        break;
                    } else {
                        std::string op = trim(operands.substr(pos, comma - pos));
                        tokens.push_back(toLowerCase(op));
                        pos = comma + 1;
                    }
                }
            }
        }
        
        return tokens;
    }
    
    bool isRegister(const std::string& str) {
        return registers.find(str) != registers.end();
    }
    
    // Sync overlapping registers (e.g., when AL changes, update EAX)
    void syncRegisters() {
        // Sync 16-bit and 8-bit with their 32-bit counterparts
        registers["eax"] = (registers["eax"] & 0xFFFF0000) | (registers["ax"] & 0xFFFF);
        registers["ebx"] = (registers["ebx"] & 0xFFFF0000) | (registers["bx"] & 0xFFFF);
        registers["ecx"] = (registers["ecx"] & 0xFFFF0000) | (registers["cx"] & 0xFFFF);
        registers["edx"] = (registers["edx"] & 0xFFFF0000) | (registers["dx"] & 0xFFFF);
        
        registers["ax"] = (registers["ah"] << 8) | registers["al"];
        registers["bx"] = (registers["bh"] << 8) | registers["bl"];
        registers["cx"] = (registers["ch"] << 8) | registers["cl"];
        registers["dx"] = (registers["dh"] << 8) | registers["dl"];
        
        registers["eax"] = (registers["eax"] & 0xFFFF0000) | registers["ax"];
        registers["ebx"] = (registers["ebx"] & 0xFFFF0000) | registers["bx"];
        registers["ecx"] = (registers["ecx"] & 0xFFFF0000) | registers["cx"];
        registers["edx"] = (registers["edx"] & 0xFFFF0000) | registers["dx"];
    }
    
    int32_t getValue(const std::string& operand) {
        std::string op = toLowerCase(operand);
        
        if (isRegister(op)) {
            syncRegisters();
            
            // Extract proper values for 8-bit registers
            if (op == "al") return registers["eax"] & 0xFF;
            if (op == "ah") return (registers["eax"] >> 8) & 0xFF;
            if (op == "bl") return registers["ebx"] & 0xFF;
            if (op == "bh") return (registers["ebx"] >> 8) & 0xFF;
            if (op == "cl") return registers["ecx"] & 0xFF;
            if (op == "ch") return (registers["ecx"] >> 8) & 0xFF;
            if (op == "dl") return registers["edx"] & 0xFF;
            if (op == "dh") return (registers["edx"] >> 8) & 0xFF;
            
            // 16-bit registers
            if (op == "ax") return registers["eax"] & 0xFFFF;
            if (op == "bx") return registers["ebx"] & 0xFFFF;
            if (op == "cx") return registers["ecx"] & 0xFFFF;
            if (op == "dx") return registers["edx"] & 0xFFFF;
            
            return registers[op];
        } else {
            // Parse immediate value
            if (op.find("0x") == 0 || op.find("0X") == 0) {
                return std::stoi(op, nullptr, 16);
            } else {
                return std::stoi(op);
            }
        }
    }
    
    void setValue(const std::string& operand, int32_t value) {
        std::string op = toLowerCase(operand);
        
        if (isRegister(op)) {
            // Handle 8-bit registers
            if (op == "al") {
                registers["eax"] = (registers["eax"] & 0xFFFFFF00) | (value & 0xFF);
                registers["al"] = value & 0xFF;
                registers["ax"] = registers["eax"] & 0xFFFF;
            } else if (op == "ah") {
                registers["eax"] = (registers["eax"] & 0xFFFF00FF) | ((value & 0xFF) << 8);
                registers["ah"] = value & 0xFF;
                registers["ax"] = registers["eax"] & 0xFFFF;
            } else if (op == "bl") {
                registers["ebx"] = (registers["ebx"] & 0xFFFFFF00) | (value & 0xFF);
                registers["bl"] = value & 0xFF;
                registers["bx"] = registers["ebx"] & 0xFFFF;
            } else if (op == "bh") {
                registers["ebx"] = (registers["ebx"] & 0xFFFF00FF) | ((value & 0xFF) << 8);
                registers["bh"] = value & 0xFF;
                registers["bx"] = registers["ebx"] & 0xFFFF;
            } else if (op == "cl") {
                registers["ecx"] = (registers["ecx"] & 0xFFFFFF00) | (value & 0xFF);
                registers["cl"] = value & 0xFF;
                registers["cx"] = registers["ecx"] & 0xFFFF;
            } else if (op == "ch") {
                registers["ecx"] = (registers["ecx"] & 0xFFFF00FF) | ((value & 0xFF) << 8);
                registers["ch"] = value & 0xFF;
                registers["cx"] = registers["ecx"] & 0xFFFF;
            } else if (op == "dl") {
                registers["edx"] = (registers["edx"] & 0xFFFFFF00) | (value & 0xFF);
                registers["dl"] = value & 0xFF;
                registers["dx"] = registers["edx"] & 0xFFFF;
            } else if (op == "dh") {
                registers["edx"] = (registers["edx"] & 0xFFFF00FF) | ((value & 0xFF) << 8);
                registers["dh"] = value & 0xFF;
                registers["dx"] = registers["edx"] & 0xFFFF;
            }
            // Handle 16-bit registers
            else if (op == "ax") {
                registers["eax"] = (registers["eax"] & 0xFFFF0000) | (value & 0xFFFF);
                registers["ax"] = value & 0xFFFF;
                registers["al"] = value & 0xFF;
                registers["ah"] = (value >> 8) & 0xFF;
            } else if (op == "bx") {
                registers["ebx"] = (registers["ebx"] & 0xFFFF0000) | (value & 0xFFFF);
                registers["bx"] = value & 0xFFFF;
                registers["bl"] = value & 0xFF;
                registers["bh"] = (value >> 8) & 0xFF;
            } else if (op == "cx") {
                registers["ecx"] = (registers["ecx"] & 0xFFFF0000) | (value & 0xFFFF);
                registers["cx"] = value & 0xFFFF;
                registers["cl"] = value & 0xFF;
                registers["ch"] = (value >> 8) & 0xFF;
            } else if (op == "dx") {
                registers["edx"] = (registers["edx"] & 0xFFFF0000) | (value & 0xFFFF);
                registers["dx"] = value & 0xFFFF;
                registers["dl"] = value & 0xFF;
                registers["dh"] = (value >> 8) & 0xFF;
            }
            // Handle 32-bit registers
            else {
                registers[op] = static_cast<uint32_t>(value);
                
                // Update corresponding 16-bit and 8-bit registers
                if (op == "eax") {
                    registers["ax"] = value & 0xFFFF;
                    registers["al"] = value & 0xFF;
                    registers["ah"] = (value >> 8) & 0xFF;
                } else if (op == "ebx") {
                    registers["bx"] = value & 0xFFFF;
                    registers["bl"] = value & 0xFF;
                    registers["bh"] = (value >> 8) & 0xFF;
                } else if (op == "ecx") {
                    registers["cx"] = value & 0xFFFF;
                    registers["cl"] = value & 0xFF;
                    registers["ch"] = (value >> 8) & 0xFF;
                } else if (op == "edx") {
                    registers["dx"] = value & 0xFFFF;
                    registers["dl"] = value & 0xFF;
                    registers["dh"] = (value >> 8) & 0xFF;
                }
            }
        }
    }
    
    void updateFlags(int32_t result) {
        ZF = (result == 0);
        SF = (result < 0);
    }
    
    void executeInstruction(const std::string& instr) {
        auto tokens = tokenize(instr);
        if (tokens.empty()) return;
        
        std::string op = tokens[0];
        
        if (op == "mov" && tokens.size() == 3) {
            setValue(tokens[1], getValue(tokens[2]));
        }
        else if (op == "add" && tokens.size() == 3) {
            int32_t val1 = getValue(tokens[1]);
            int32_t val2 = getValue(tokens[2]);
            int64_t result = static_cast<int64_t>(val1) + static_cast<int64_t>(val2);
            setValue(tokens[1], static_cast<int32_t>(result));
            updateFlags(static_cast<int32_t>(result));
            CF = (result > INT32_MAX || result < INT32_MIN);
        }
        else if (op == "sub" && tokens.size() == 3) {
            int32_t val1 = getValue(tokens[1]);
            int32_t val2 = getValue(tokens[2]);
            int64_t result = static_cast<int64_t>(val1) - static_cast<int64_t>(val2);
            setValue(tokens[1], static_cast<int32_t>(result));
            updateFlags(static_cast<int32_t>(result));
            CF = (result < INT32_MIN || result > INT32_MAX);
        }
        else if (op == "inc" && tokens.size() == 2) {
            int32_t val = getValue(tokens[1]);
            setValue(tokens[1], val + 1);
            updateFlags(val + 1);
        }
        else if (op == "dec" && tokens.size() == 2) {
            int32_t val = getValue(tokens[1]);
            setValue(tokens[1], val - 1);
            updateFlags(val - 1);
        }
        else if (op == "mul" && tokens.size() == 2) {
            int32_t val1 = getValue("eax");
            int32_t val2 = getValue(tokens[1]);
            int64_t result = static_cast<int64_t>(val1) * static_cast<int64_t>(val2);
            registers["eax"] = static_cast<uint32_t>(result & 0xFFFFFFFF);
            registers["edx"] = static_cast<uint32_t>((result >> 32) & 0xFFFFFFFF);
        }
        else if (op == "imul" && tokens.size() == 3) {
            int32_t val1 = getValue(tokens[1]);
            int32_t val2 = getValue(tokens[2]);
            int64_t result = static_cast<int64_t>(val1) * static_cast<int64_t>(val2);
            setValue(tokens[1], static_cast<int32_t>(result));
        }
        else if (op == "div" && tokens.size() == 2) {
            int32_t divisor = getValue(tokens[1]);
            if (divisor == 0) {
                std::cerr << "Error: Division by zero" << std::endl;
                running = false;
                return;
            }
            int32_t dividend = getValue("eax");
            registers["eax"] = dividend / divisor;
            registers["edx"] = dividend % divisor;
        }
        else if (op == "and" && tokens.size() == 3) {
            int32_t val1 = getValue(tokens[1]);
            int32_t val2 = getValue(tokens[2]);
            int32_t result = val1 & val2;
            setValue(tokens[1], result);
            updateFlags(result);
        }
        else if (op == "or" && tokens.size() == 3) {
            int32_t val1 = getValue(tokens[1]);
            int32_t val2 = getValue(tokens[2]);
            int32_t result = val1 | val2;
            setValue(tokens[1], result);
            updateFlags(result);
        }
        else if (op == "xor" && tokens.size() == 3) {
            int32_t val1 = getValue(tokens[1]);
            int32_t val2 = getValue(tokens[2]);
            int32_t result = val1 ^ val2;
            setValue(tokens[1], result);
            updateFlags(result);
        }
        else if (op == "not" && tokens.size() == 2) {
            int32_t val = getValue(tokens[1]);
            setValue(tokens[1], ~val);
        }
        else if (op == "shl" && tokens.size() == 3) {
            int32_t val1 = getValue(tokens[1]);
            int32_t val2 = getValue(tokens[2]);
            int32_t result = val1 << val2;
            setValue(tokens[1], result);
            updateFlags(result);
        }
        else if (op == "shr" && tokens.size() == 3) {
            uint32_t val1 = static_cast<uint32_t>(getValue(tokens[1]));
            int32_t val2 = getValue(tokens[2]);
            int32_t result = val1 >> val2;
            setValue(tokens[1], result);
            updateFlags(result);
        }
        else if (op == "cmp" && tokens.size() == 3) {
            int32_t val1 = getValue(tokens[1]);
            int32_t val2 = getValue(tokens[2]);
            int32_t result = val1 - val2;
            updateFlags(result);
        }
        else if (op == "jmp" && tokens.size() == 2) {
            if (labels.find(tokens[1]) != labels.end()) {
                pc = labels[tokens[1]];
                return;
            }
        }
        else if (op == "je" && tokens.size() == 2) {
            if (ZF && labels.find(tokens[1]) != labels.end()) {
                pc = labels[tokens[1]];
                return;
            }
        }
        else if (op == "jne" && tokens.size() == 2) {
            if (!ZF && labels.find(tokens[1]) != labels.end()) {
                pc = labels[tokens[1]];
                return;
            }
        }
        else if (op == "jg" && tokens.size() == 2) {
            if (!ZF && !SF && labels.find(tokens[1]) != labels.end()) {
                pc = labels[tokens[1]];
                return;
            }
        }
        else if (op == "jl" && tokens.size() == 2) {
            if (SF && labels.find(tokens[1]) != labels.end()) {
                pc = labels[tokens[1]];
                return;
            }
        }
        else if (op == "jge" && tokens.size() == 2) {
            if (!SF && labels.find(tokens[1]) != labels.end()) {
                pc = labels[tokens[1]];
                return;
            }
        }
        else if (op == "jle" && tokens.size() == 2) {
            if ((SF || ZF) && labels.find(tokens[1]) != labels.end()) {
                pc = labels[tokens[1]];
                return;
            }
        }
        else if (op == "push" && tokens.size() == 2) {
            int32_t val = getValue(tokens[1]);
            registers["esp"] -= 4;
            uint32_t addr = registers["esp"];
            if (addr < memory.size() - 3) {
                memory[addr] = val & 0xFF;
                memory[addr + 1] = (val >> 8) & 0xFF;
                memory[addr + 2] = (val >> 16) & 0xFF;
                memory[addr + 3] = (val >> 24) & 0xFF;
            }
        }
        else if (op == "pop" && tokens.size() == 2) {
            uint32_t addr = registers["esp"];
            if (addr < memory.size() - 3) {
                int32_t val = memory[addr] | (memory[addr + 1] << 8) | 
                             (memory[addr + 2] << 16) | (memory[addr + 3] << 24);
                setValue(tokens[1], val);
            }
            registers["esp"] += 4;
        }
        else if (op == "call" && tokens.size() == 2) {
            registers["esp"] -= 4;
            uint32_t addr = registers["esp"];
            uint32_t retAddr = pc + 1;
            if (addr < memory.size() - 3) {
                memory[addr] = retAddr & 0xFF;
                memory[addr + 1] = (retAddr >> 8) & 0xFF;
                memory[addr + 2] = (retAddr >> 16) & 0xFF;
                memory[addr + 3] = (retAddr >> 24) & 0xFF;
            }
            if (labels.find(tokens[1]) != labels.end()) {
                pc = labels[tokens[1]];
                return;
            }
        }
        else if (op == "ret") {
            uint32_t addr = registers["esp"];
            if (addr < memory.size() - 3) {
                uint32_t retAddr = memory[addr] | (memory[addr + 1] << 8) | 
                                   (memory[addr + 2] << 16) | (memory[addr + 3] << 24);
                registers["esp"] += 4;
                pc = retAddr;
                return;
            }
        }
        else if (op == "nop") {
            // Do nothing
        }
        else if (op == "hlt" || op == "halt") {
            running = false;
            return;
        }
        else if (op == "int" && tokens.size() == 2) {
            // Handle interrupt (simplified)
            int interrupt = getValue(tokens[1]);
            if (interrupt == 0x21) {
                // DOS interrupt - handle output
                int ah = getValue("ah");
                if (ah == 0x02) {
                    // Output character in DL
                    char ch = static_cast<char>(getValue("dl"));
                    output << ch;
                    std::cout << ch << std::flush;
                } else if (ah == 0x09) {
                    // Output string (DS:DX)
                    uint32_t addr = getValue("edx");
                    while (addr < memory.size() && memory[addr] != '$') {
                        char ch = memory[addr];
                        output << ch;
                        std::cout << ch << std::flush;
                        addr++;
                    }
                }
            } else if (interrupt == 0x80) {
                // Linux system call
                int syscall = getValue("eax");
                if (syscall == 1 || syscall == 4) {
                    // sys_write
                    int fd = getValue("ebx");
                    uint32_t buf = getValue("ecx");
                    int count = getValue("edx");
                    if (fd == 1) {  // stdout
                        for (int i = 0; i < count && buf + i < memory.size(); i++) {
                            char ch = memory[buf + i];
                            output << ch;
                            std::cout << ch << std::flush;
                        }
                    }
                }
            }
        }
        else if (op == "print" && tokens.size() == 2) {
            // Custom print instruction for easy output
            int32_t val = getValue(tokens[1]);
            output << val;
            std::cout << val << std::flush;
        }
        else if (op == "printc" && tokens.size() == 2) {
            // Print character
            char ch = static_cast<char>(getValue(tokens[1]));
            output << ch;
            std::cout << ch << std::flush;
        }
        else {
            std::cerr << "Unknown or unsupported instruction: " << instr << std::endl;
        }
        
        pc++;
    }
    
    void run() {
        while (running && pc < instructions.size()) {
            executeInstruction(instructions[pc]);
        }
    }
    
    void printRegisters() {
        std::cout << "\n=== 32-bit Registers ===" << std::endl;
        std::cout << "EAX: 0x" << std::hex << std::setw(8) << std::setfill('0') << registers["eax"] << " (" << std::dec << static_cast<int32_t>(registers["eax"]) << ")" << std::endl;
        std::cout << "EBX: 0x" << std::hex << std::setw(8) << std::setfill('0') << registers["ebx"] << " (" << std::dec << static_cast<int32_t>(registers["ebx"]) << ")" << std::endl;
        std::cout << "ECX: 0x" << std::hex << std::setw(8) << std::setfill('0') << registers["ecx"] << " (" << std::dec << static_cast<int32_t>(registers["ecx"]) << ")" << std::endl;
        std::cout << "EDX: 0x" << std::hex << std::setw(8) << std::setfill('0') << registers["edx"] << " (" << std::dec << static_cast<int32_t>(registers["edx"]) << ")" << std::endl;
        std::cout << "ESI: 0x" << std::hex << std::setw(8) << std::setfill('0') << registers["esi"] << " (" << std::dec << static_cast<int32_t>(registers["esi"]) << ")" << std::endl;
        std::cout << "EDI: 0x" << std::hex << std::setw(8) << std::setfill('0') << registers["edi"] << " (" << std::dec << static_cast<int32_t>(registers["edi"]) << ")" << std::endl;
        std::cout << "ESP: 0x" << std::hex << std::setw(8) << std::setfill('0') << registers["esp"] << " (" << std::dec << static_cast<int32_t>(registers["esp"]) << ")" << std::endl;
        std::cout << "EBP: 0x" << std::hex << std::setw(8) << std::setfill('0') << registers["ebp"] << " (" << std::dec << static_cast<int32_t>(registers["ebp"]) << ")" << std::endl;
        std::cout << "EIP: 0x" << std::hex << std::setw(8) << std::setfill('0') << registers["eip"] << " (" << std::dec << static_cast<int32_t>(registers["eip"]) << ")" << std::endl;
        
        std::cout << "\n=== 16-bit Registers ===" << std::endl;
        std::cout << "AX: 0x" << std::hex << std::setw(4) << std::setfill('0') << (registers["eax"] & 0xFFFF) << " (" << std::dec << (registers["eax"] & 0xFFFF) << ")" << std::endl;
        std::cout << "BX: 0x" << std::hex << std::setw(4) << std::setfill('0') << (registers["ebx"] & 0xFFFF) << " (" << std::dec << (registers["ebx"] & 0xFFFF) << ")" << std::endl;
        std::cout << "CX: 0x" << std::hex << std::setw(4) << std::setfill('0') << (registers["ecx"] & 0xFFFF) << " (" << std::dec << (registers["ecx"] & 0xFFFF) << ")" << std::endl;
        std::cout << "DX: 0x" << std::hex << std::setw(4) << std::setfill('0') << (registers["edx"] & 0xFFFF) << " (" << std::dec << (registers["edx"] & 0xFFFF) << ")" << std::endl;
        
        std::cout << "\n=== 8-bit Registers ===" << std::endl;
        std::cout << "AL: 0x" << std::hex << std::setw(2) << std::setfill('0') << (registers["eax"] & 0xFF) << " (" << std::dec << (registers["eax"] & 0xFF) << ")" << std::endl;
        std::cout << "AH: 0x" << std::hex << std::setw(2) << std::setfill('0') << ((registers["eax"] >> 8) & 0xFF) << " (" << std::dec << ((registers["eax"] >> 8) & 0xFF) << ")" << std::endl;
        std::cout << "BL: 0x" << std::hex << std::setw(2) << std::setfill('0') << (registers["ebx"] & 0xFF) << " (" << std::dec << (registers["ebx"] & 0xFF) << ")" << std::endl;
        std::cout << "BH: 0x" << std::hex << std::setw(2) << std::setfill('0') << ((registers["ebx"] >> 8) & 0xFF) << " (" << std::dec << ((registers["ebx"] >> 8) & 0xFF) << ")" << std::endl;
        std::cout << "CL: 0x" << std::hex << std::setw(2) << std::setfill('0') << (registers["ecx"] & 0xFF) << " (" << std::dec << (registers["ecx"] & 0xFF) << ")" << std::endl;
        std::cout << "CH: 0x" << std::hex << std::setw(2) << std::setfill('0') << ((registers["ecx"] >> 8) & 0xFF) << " (" << std::dec << ((registers["ecx"] >> 8) & 0xFF) << ")" << std::endl;
        std::cout << "DL: 0x" << std::hex << std::setw(2) << std::setfill('0') << (registers["edx"] & 0xFF) << " (" << std::dec << (registers["edx"] & 0xFF) << ")" << std::endl;
        std::cout << "DH: 0x" << std::hex << std::setw(2) << std::setfill('0') << ((registers["edx"] >> 8) & 0xFF) << " (" << std::dec << ((registers["edx"] >> 8) & 0xFF) << ")" << std::endl;
        
        std::cout << "\n=== Segment Registers ===" << std::endl;
        std::cout << "CS: 0x" << std::hex << std::setw(4) << std::setfill('0') << registers["cs"] << std::endl;
        std::cout << "DS: 0x" << std::hex << std::setw(4) << std::setfill('0') << registers["ds"] << std::endl;
        std::cout << "SS: 0x" << std::hex << std::setw(4) << std::setfill('0') << registers["ss"] << std::endl;
        std::cout << "ES: 0x" << std::hex << std::setw(4) << std::setfill('0') << registers["es"] << std::endl;
        std::cout << "FS: 0x" << std::hex << std::setw(4) << std::setfill('0') << registers["fs"] << std::endl;
        std::cout << "GS: 0x" << std::hex << std::setw(4) << std::setfill('0') << registers["gs"] << std::endl;
        
        std::cout << "\n=== Flags ===" << std::endl;
        std::cout << "ZF=" << ZF << " SF=" << SF << " CF=" << CF << " OF=" << OF << " PF=" << PF << " AF=" << AF << std::endl;
    }
    
    std::string getOutput() {
        return output.str();
    }
};

int main(int argc, char* argv[]) {
    if (argc < 2) {
        std::cerr << "Usage: " << argv[0] << " <assembly_file>" << std::endl;
        return 1;
    }
    
    X86Simulator sim;
    
    if (!sim.loadProgram(argv[1])) {
        return 1;
    }
    
    std::cout << "Starting x86 simulation..." << std::endl;
    sim.run();
    std::cout << "\n\nSimulation completed." << std::endl;
    
    std::string programOutput = sim.getOutput();
    if (!programOutput.empty()) {
        std::cout << "\n=== Program Output ===" << std::endl;
        std::cout << programOutput << std::endl;
    }
    
    sim.printRegisters();
    
    return 0;
}