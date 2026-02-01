#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/generators/catch_generators_adapters.hpp>
#include <catch2/generators/catch_generators_random.hpp>    

#include "cpu.hpp"

#define GEN_REGS GENERATE(0, 1, 2, 3, 4, 5, 7) // 8 bit registers B, C, D, E, H, L, A
#define GEN_REG_PAIR GENERATE(0b00, 0b01, 0b10, 0b11) // 16 bit register (pairs) BC, DE, HL, SP
#define GEN_ADDRESS GENERATE(take(2, random(0, 0xFFFF))) // 2 random 16 bit addresses
#define GEN_VALUE GENERATE(take(2, random(0, 0xFF))); // 2 random 8 bit values

TEST_CASE_METHOD(Cpu, "CPU") {
    std::stringstream fakerom;

    SECTION("Data Transfer Group") {
        SECTION("MVI") {
            SECTION("MVI r, data") {
                auto r = GEN_REGS;
                uint8_t instruction = 0b00000110 | (r << 3);
                fakerom.put(instruction); // MVI A, data
                auto value = GEN_VALUE;
                fakerom.put(value); // data

                REQUIRE(this->loadRom(fakerom) == 0);
                this->decode();
                REQUIRE(*CpuTestWrapper::getreg(r, *this) == value);
            }

            SECTION("MVI M, data") {
                uint16_t address = GEN_ADDRESS;
                this->regs.setHL(address);
                
                uint8_t instruction = 0b00110110;
                fakerom.put(instruction); // MVI M
                uint8_t data = GEN_VALUE;
                fakerom.put(data);

                REQUIRE(this->loadRom(fakerom) == 0);
                this->decode();
                REQUIRE(this->memory.read(address) == data);
            }
        }
        
        SECTION("MOV") {
            SECTION("MOV r1, r2") {
                auto r1 = GEN_REGS;
                auto r2 = GEN_REGS;
                uint8_t value = GEN_VALUE;

                *CpuTestWrapper::getreg(r2, *this) = value;
                
                uint8_t instruction = 0b01000000 | (r1 << 3) | r2;
                fakerom.put(instruction);
                this->loadRom(fakerom);
                this->decode();
                
                REQUIRE(*CpuTestWrapper::getreg(r1, *this) == value);
            }
            SECTION("MOV r, M") {
                auto r = GEN_REGS;

                uint16_t address = GEN_ADDRESS;
                uint8_t value = GEN_VALUE;
                this->memory.write(address, value);
                this->regs.setHL(address);
                
                uint8_t instruction = 0b01000110 | (r << 3);
                fakerom.put(instruction);
                this->loadRom(fakerom);
                this->decode();

                REQUIRE(value == *CpuTestWrapper::getreg(r, *this));
            }
            SECTION("MOV M, r") {
                auto r = GEN_REGS;
                uint16_t address = GEN_ADDRESS;
                uint8_t value = GEN_VALUE

                *CpuTestWrapper::getreg(r, *this) = value;
                this->regs.setHL(address);

                uint8_t instruction = 0b01110000 | r;
                fakerom.put(instruction);
                this->loadRom(fakerom);
                this->decode();
                
                CAPTURE(r, address, (uint16_t)value);
                // H and L are changed after setting the register to value,
                // so we can't compare the memory location to value we need to get the register value.
                REQUIRE(*CpuTestWrapper::getreg(r, *this) == this->memory.read(address));
            }
        }
        
        SECTION("LXI") {
            auto rp = GEN_REG_PAIR;
            uint8_t byte2 = GEN_VALUE;
            uint8_t byte3 = GEN_VALUE;

            uint16_t instruction = 0b00000001 | (rp << 4);
            fakerom.put(instruction);
            fakerom.put(byte2);
            fakerom.put(byte3);
            this->loadRom(fakerom);
            this->decode();

            uint16_t value = (byte3 << 8) | byte2;
            REQUIRE(value == CpuTestWrapper::getRegPairValue(rp, *this));
        }
        
        SECTION("LDA") {
            uint16_t address = GEN_ADDRESS;
            uint8_t value = GEN_VALUE;
            
            this->memory.write(address, value);
            uint8_t byte2 = address & 0xFF;
            uint8_t byte3 = address >> 8;

            uint8_t instruction = 0b00111010;
            fakerom.put(instruction);
            fakerom.put(byte2);
            fakerom.put(byte3);
            this->loadRom(fakerom);
            this->decode();

            REQUIRE(value == this->regs.A);
        }

        SECTION("STA") {
            uint8_t value = GEN_VALUE;
            uint16_t address = GEN_ADDRESS;

            this->regs.A = value;
            uint8_t byte2 = address & 0xFF;
            uint8_t byte3 = address >> 8;

            uint8_t instruction = 0b00110010;
            fakerom.put(instruction);
            fakerom.put(byte2);
            fakerom.put(byte3);
            this->loadRom(fakerom);
            this->decode();

            REQUIRE(value == this->memory.read(address));
        }

        SECTION("LHLD") {
            uint16_t address = GEN_ADDRESS;
            uint8_t value1 = GEN_VALUE;
            uint8_t value2 = GEN_VALUE;

            this->memory.write(address, value1);
            this->memory.write(address+1, value2);
            uint8_t byte2 = address & 0xFF;
            uint8_t byte3 = address >> 8;

            uint8_t instruction = 0b00101010;
            fakerom.put(instruction);
            fakerom.put(byte2);
            fakerom.put(byte3);
            this->loadRom(fakerom);
            this->decode();

            REQUIRE(value1 == this->regs.L);
            REQUIRE(value2 == this->regs.H);
        }

        SECTION("SHLD") {
            uint16_t address = GEN_ADDRESS;
            uint8_t value1 = GEN_VALUE;
            uint8_t value2 = GEN_VALUE;

            this->regs.L = value1;
            this->regs.H = value2;
            uint8_t byte2 = address & 0xFF;
            uint8_t byte3 = address >> 8;

            uint8_t instruction = 0b00100010;
            fakerom.put(instruction);
            fakerom.put(byte2);
            fakerom.put(byte3);
            this->loadRom(fakerom);
            this->decode();

            REQUIRE(value1 == this->memory.read(address));
            REQUIRE(value2 == this->memory.read(address+1));
        }

        SECTION("LDAX") {
            auto rp = GENERATE(0b00, 0b01);  // Only register pairs BC and DE
            uint16_t address = GEN_ADDRESS;
            uint8_t value = GEN_VALUE;

            CpuTestWrapper::setRegPairValue(rp, *this, address);
            this->memory.write(address, value);

            uint8_t instruction = 0b00001010 | (rp << 4);
            fakerom.put(instruction);
            this->loadRom(fakerom);
            this->decode();

            REQUIRE(value == this->regs.A);
        }

        SECTION("STAX") {
            auto rp = GENERATE(0b00, 0b01);  // Only register pairs BC and DE
            uint16_t address = GEN_ADDRESS;
            uint8_t value = GEN_VALUE;

            this->regs.A = value;
            CpuTestWrapper::setRegPairValue(rp, *this, address);

            uint8_t instruction = 0b00000010 | (rp << 4);
            fakerom.put(instruction);
            this->loadRom(fakerom);
            this->decode();

            REQUIRE(value == this->memory.read(address));
        }
    
        SECTION("XCHG") {
            uint8_t valueH = GEN_VALUE;
            uint8_t valueL = GEN_VALUE;
            uint8_t valueD = GEN_VALUE;
            uint8_t valueE = GEN_VALUE;

            this->regs.H = valueH;
            this->regs.L = valueL;
            this->regs.D = valueD;
            this->regs.E = valueE;

            uint8_t instruction = 0b11101011;
            fakerom.put(instruction);
            this->loadRom(fakerom);
            this->decode();

            REQUIRE(this->regs.H == valueD);
            REQUIRE(this->regs.L == valueE);
            REQUIRE(this->regs.D == valueH);
            REQUIRE(this->regs.E == valueL);
        }
    }

    SECTION("Arithmetic Group") {
        SECTION("ADD") {
            SECTION("ADDITION") {
                uint8_t valueA = GEN_VALUE;
                this->regs.A = valueA;
                
                uint8_t valueToAdd = GEN_VALUE;

                SECTION("ADD r") {
                    auto r = GEN_REGS;

                    uint8_t* reg = CpuTestWrapper::getreg(r, *this);
                    *reg = valueToAdd;
                    uint8_t sum = this->regs.A + *reg;

                    uint8_t instruction = 0b10000000 | r;
                    fakerom.put(instruction);
                    this->loadRom(fakerom);
                    this->decode();

                    CAPTURE(r, (int)valueA, (int)valueToAdd, (int)sum, (int)this->regs.A);
                    REQUIRE(sum == this->regs.A);
                }

                SECTION("ADD m") {
                    uint16_t address = GEN_ADDRESS;

                    this->memory.write(address, valueToAdd);
                    this->regs.setHL(address);

                    uint8_t sum = this->regs.A + valueToAdd;

                    uint8_t instruction = 0b10000110;
                    fakerom.put(instruction);
                    this->loadRom(fakerom);
                    this->decode();

                    CAPTURE((int)valueA, (int)valueToAdd, (int)sum,
                            (int)this->regs.A);
                    REQUIRE(sum == this->regs.A);
                }
            }
            
            SECTION("FLAGS") {
                SECTION("Zero") {
                    uint8_t valueA = GEN_VALUE;
                    this->regs.A = valueA;
                    uint8_t valueToAdd = -valueA;

                    uint8_t sum;

                    SECTION("ADD r") {
                        auto r = GEN_REGS;

                        if (r == 7) { // if chosen register is A
                            valueA = 0;
                            valueToAdd = 0;
                            this->regs.A = 0;
                        }

                        uint8_t* reg = CpuTestWrapper::getreg(r, *this);
                        *reg = valueToAdd;
                        sum = this->regs.A + *reg;

                        uint8_t instruction = 0b10000000 | r;
                        fakerom.put(instruction);
                        this->loadRom(fakerom);
                        this->decode();

                        CAPTURE(r, (int)valueA, (int)valueToAdd, (int)sum,
                                (int)this->regs.A);
                        REQUIRE(sum == this->regs.A);
                        REQUIRE(sum == 0);
                        REQUIRE(this->regs.getZero() == true);
                    }

                    SECTION("ADD m") {
                        uint16_t address = GEN_ADDRESS;

                        this->memory.write(address, valueToAdd);
                        this->regs.setHL(address);

                        sum = this->regs.A + valueToAdd;

                        uint8_t instruction = 0b10000110;
                        fakerom.put(instruction);
                        this->loadRom(fakerom);
                        this->decode();

                        CAPTURE((int)valueA, (int)valueToAdd, (int)sum,
                                (int)this->regs.A);
                        REQUIRE(sum == this->regs.A);
                        REQUIRE(sum == 0);
                        REQUIRE(this->regs.getZero() == true);
                    }
                }
            
                SECTION("Sign") {
                    uint8_t valueA = 0b01000000; // 64
                    this->regs.A = valueA;
                    uint8_t valueToAdd = 0b01000001; // 65

                    SECTION("ADD r") {
                        auto r = GEN_REGS;

                        uint8_t* reg = CpuTestWrapper::getreg(r, *this);
                        *reg = valueToAdd;
                        uint8_t sum = this->regs.A + *reg;

                        uint8_t instruction = 0b10000000 | r;
                        fakerom.put(instruction);
                        this->loadRom(fakerom);
                        this->decode();

                        CAPTURE(r, (int)valueA, (int)valueToAdd, (int)sum,
                                (int)this->regs.A);
                        REQUIRE(sum == this->regs.A);
                        REQUIRE(sum >= 128);
                        REQUIRE(this->regs.getSign() == true);
                    }

                    SECTION("ADD m") {
                        uint16_t address = GEN_ADDRESS;

                        this->memory.write(address, valueToAdd);
                        this->regs.setHL(address);

                        uint8_t sum = this->regs.A + valueToAdd;

                        uint8_t instruction = 0b10000110;
                        fakerom.put(instruction);
                        this->loadRom(fakerom);
                        this->decode();

                        CAPTURE((int)valueA, (int)valueToAdd, (int)sum,
                                (int)this->regs.A);
                        REQUIRE(sum == this->regs.A);
                        REQUIRE(sum >= 128);
                        REQUIRE(this->regs.getSign() == true);
                    }
                }
           
                SECTION("Parity") {
                    uint8_t valueA = GEN_VALUE;
                    this->regs.A = valueA;
                    uint8_t valueToAdd = GEN_VALUE;

                    SECTION("ADD r") {
                        auto r = GEN_REGS;

                        uint8_t* reg = CpuTestWrapper::getreg(r, *this);
                        *reg = valueToAdd;
                        uint8_t sum = this->regs.A + *reg;

                        uint8_t instruction = 0b10000000 | r;
                        fakerom.put(instruction);
                        this->loadRom(fakerom);
                        this->decode();

                        CAPTURE(r, (int)valueA, (int)valueToAdd, (int)sum,
                                (int)this->regs.A);
                        REQUIRE(sum == this->regs.A);
                        REQUIRE(!(std::popcount(sum) % 2) == this->regs.getParity());
                    }

                    SECTION("ADD m") {
                        uint16_t address = GEN_ADDRESS;

                        this->memory.write(address, valueToAdd);
                        this->regs.setHL(address);

                        uint8_t sum = this->regs.A + valueToAdd;

                        uint8_t instruction = 0b10000110;
                        fakerom.put(instruction);
                        this->loadRom(fakerom);
                        this->decode();

                        CAPTURE((int)valueA, (int)valueToAdd, (int)sum,
                                (int)this->regs.A);
                        REQUIRE(sum == this->regs.A);
                        REQUIRE(!(std::popcount(sum) % 2) == this->regs.getParity());
                    }
                }
           
                SECTION("Carry") {
                    SECTION("Bit set") {
                        uint8_t valueA = 0b01111111;  // 127;
                        this->regs.A = valueA;
                        uint8_t valueToAdd = 0b10000011;  // 131

                        SECTION("ADD r") {
                            auto r = GEN_REGS;

                            uint8_t* reg = CpuTestWrapper::getreg(r, *this);
                            *reg = valueToAdd;
                            uint8_t sum = this->regs.A + *reg;

                            uint8_t instruction = 0b10000000 | r;
                            fakerom.put(instruction);
                            this->loadRom(fakerom);
                            this->decode();

                            CAPTURE(r, (int)valueA, (int)valueToAdd, (int)sum,
                                    (int)this->regs.A);
                            REQUIRE(sum == this->regs.A);
                            REQUIRE(true == this->regs.getCarry());
                        }

                        SECTION("ADD m") {
                            uint16_t address = GEN_ADDRESS;

                            this->memory.write(address, valueToAdd);
                            this->regs.setHL(address);

                            uint8_t sum = this->regs.A + valueToAdd;

                            uint8_t instruction = 0b10000110;
                            fakerom.put(instruction);
                            this->loadRom(fakerom);
                            this->decode();

                            CAPTURE((int)valueA, (int)valueToAdd, (int)sum,
                                    (int)this->regs.A);
                            REQUIRE(sum == this->regs.A);
                            REQUIRE(true == this->regs.getCarry());
                        }
                    }

                    SECTION("Bit unset") {
                        uint8_t valueA = 0b01111111;  // 127;
                        this->regs.A = valueA;
                        uint8_t valueToAdd = 0b00000011;  // 131

                        SECTION("ADD r") {
                            auto r = GEN_REGS;

                            uint8_t* reg = CpuTestWrapper::getreg(r, *this);
                            *reg = valueToAdd;
                            uint8_t sum = this->regs.A + *reg;

                            uint8_t instruction = 0b10000000 | r;
                            fakerom.put(instruction);
                            this->loadRom(fakerom);
                            this->decode();

                            CAPTURE(r, (int)valueA, (int)valueToAdd, (int)sum,
                                    (int)this->regs.A);
                            REQUIRE(sum == this->regs.A);
                            REQUIRE(false == this->regs.getCarry());
                        }

                        SECTION("ADD m") {
                            uint16_t address = GEN_ADDRESS;

                            this->memory.write(address, valueToAdd);
                            this->regs.setHL(address);

                            uint8_t sum = this->regs.A + valueToAdd;

                            uint8_t instruction = 0b10000110;
                            fakerom.put(instruction);
                            this->loadRom(fakerom);
                            this->decode();

                            CAPTURE((int)valueA, (int)valueToAdd, (int)sum,
                                    (int)this->regs.A);
                            REQUIRE(sum == this->regs.A);
                            REQUIRE(false == this->regs.getCarry());
                        }
                    }
                }
            }
        }
    }
}   