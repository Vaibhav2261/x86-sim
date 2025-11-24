import Simulator from './simulator'

describe('Simulator core', () => {
  test('basic arithmetic: mov/add', () => {
    const sim = new Simulator()
    sim.loadProgram('mov eax, 5\nadd eax, 3\nhlt')
    sim.run()
    const regs = sim.getRegisters()
    expect(regs['eax']).toBe(8)
  })

  test('printc outputs characters', () => {
    const sim = new Simulator()
    sim.loadProgram('mov al, 65\nprintc al\nhlt')
    sim.run()
    expect(sim.getOutput()).toBe('A')
  })

  test('memory mov [eax] and mov reg, [mem]', () => {
    const sim = new Simulator()
    // place value 0x12345678 at memory address in eax
    sim.loadProgram('mov eax, 100\nmov [eax], 0x12345678\nmov ebx, [eax]\nhlt')
    sim.run()
    const regs = sim.getRegisters()
    expect(regs['ebx']).toBe(0x12345678)
  })
  
    test('call/ret and push/pop with memory operands', () => {
      const sim = new Simulator()
      const prog = `
        mov eax, 200
        mov [eax], 0xdeadbeef
        push dword 0x12345678
        pop ebx
        call func
        hlt
        func:
          push ebp
          mov ebp, esp
          mov ecx, [eax]
          pop ebp
          ret
      `
      sim.loadProgram(prog)
      sim.run()
      const regs = sim.getRegisters()
      expect(regs['ebx']).toBe(0x12345678)
      expect(regs['ecx']).toBe(0xdeadbeef)
    })

    test('flags: add overflow and carry', () => {
      const sim = new Simulator()
      sim.loadProgram('mov eax, 0xFFFFFFFF\nadd eax, 1\nhlt')
      sim.run()
      expect(sim.getRegisters()['eax']).toBe(0)
      // CF should be set
      expect((sim as any).CF).toBe(1)
    })
})
