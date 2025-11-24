type Regs = Record<string, number>

export class Simulator {
  regs: Regs = {}
  memory: Uint8Array
  labels: Record<string, number> = {}
  // Flags
  ZF = 0
  SF = 0
  CF = 0
  OF = 0
  PF = 0
  AF = 0
  instructions: string[] = []
  pc = 0
  running = true
  output = ''

  constructor(memorySize = 1024 * 1024) {
    this.memory = new Uint8Array(memorySize)
    this.reset()
  }

  reset() {
    this.regs = {}
    ;["eax","ebx","ecx","edx","esi","edi","esp","ebp","eip","cs","ds","ss","es","fs","gs"].forEach(r => this.regs[r]=0)
    ;["ax","bx","cx","dx","si","di","sp","bp"].forEach(r=>this.regs[r]=0)
    ;["al","ah","bl","bh","cl","ch","dl","dh"].forEach(r=>this.regs[r]=0)
    this.regs['esp'] = 0x100000
    this.labels = {}
    this.instructions = []
    this.pc = 0
    this.running = true
    this.output = ''
    this.memory.fill(0)
  }

  trim(s: string) { return s.replace(/^\s+|\s+$/g, '') }
  toLower(s: string) { return s.toLowerCase() }
  removeComment(s: string) { const i = s.indexOf(';'); return i>=0 ? s.slice(0,i) : s }

  loadProgram(text: string) {
    this.reset()
    const lines = text.split(/\r?\n/)
    for (const raw of lines) {
      const l = this.trim(this.removeComment(raw))
      if (!l) continue
      if (l.endsWith(':')) {
        const label = this.toLower(l.slice(0,-1))
        this.labels[label] = this.instructions.length
      } else {
        this.instructions.push(l)
      }
    }
  }

  tokenize(line: string) {
    const t: string[] = []
    const s = this.trim(line)
    if (!s) return t
    const sp = s.search(/\s/)
    if (sp === -1) { t.push(this.toLower(s)); return t }
    t.push(this.toLower(s.slice(0,sp)))
    const ops = this.trim(s.slice(sp))
    if (!ops) return t
    let pos = 0
    while (pos < ops.length) {
      while (pos < ops.length && /[\s\t]/.test(ops[pos])) pos++
      if (pos >= ops.length) break
      const comma = ops.indexOf(',', pos)
      if (comma === -1) { t.push(this.toLower(this.trim(ops.slice(pos)))); break }
      t.push(this.toLower(this.trim(ops.slice(pos, comma))))
      pos = comma + 1
    }
    return t
  }

  isRegister(s: string) { return s in this.regs }

  // Parse memory operand like [eax], [ebx+4], [ebp-8], [eax+ebx*4+8]
  // Accept optional size prefix before the brackets: "byte [eax]", "word [eax]", "dword [eax]"
  parseMemoryOperand(op: string): { addr: number, size: number } | null {
    let s = this.trim(op)
    let size = 4
    const sizeMatch = s.match(/^(byte|word|dword)\s+/i)
    if (sizeMatch) {
      const p = sizeMatch[1].toLowerCase()
      if (p === 'byte') size = 1
      else if (p === 'word') size = 2
      else if (p === 'dword') size = 4
      s = this.trim(s.slice(sizeMatch[0].length))
    }
    if (!s.startsWith('[') || !s.endsWith(']')) return null
    const inside = this.trim(s.slice(1, -1))
    if (!inside) return null

    // Split terms by + or - keeping sign
    const terms: {sign: number, text: string}[] = []
    let cur = ''
    let sign = +1
    for (let i = 0; i < inside.length; i++) {
      const ch = inside[i]
      if (ch === '+') { terms.push({sign, text: cur.trim()}); cur = ''; sign = +1; }
      else if (ch === '-') { terms.push({sign, text: cur.trim()}); cur = ''; sign = -1; }
      else cur += ch
    }
    terms.push({sign, text: cur.trim()})

    let addr = 0
    let hasBase = false
    for (const t of terms) {
      const txt = t.text
      if (!txt) continue
      // match register*scale
      const mRegScale = txt.match(/^([a-z][a-z0-9]*)\s*\*\s*([1248])$/i)
      if (mRegScale) {
        const reg = this.toLower(mRegScale[1])
        const scale = parseInt(mRegScale[2], 10)
        if (!this.isRegister(reg)) return null
        addr += t.sign * ((this.regs[reg] >>> 0) * scale)
        continue
      }
      // match register
      const mReg = txt.match(/^([a-z][a-z0-9]*)$/i)
      if (mReg) {
        const reg = this.toLower(mReg[1])
        if (!this.isRegister(reg)) return null
        // first register becomes base; subsequent register terms are treated as index with scale 1
        if (!hasBase) { addr += t.sign * (this.regs[reg] >>> 0); hasBase = true }
        else { addr += t.sign * (this.regs[reg] >>> 0) }
        continue
      }
      // immediate (hex or decimal)
      const immMatch = txt.match(/^(0x[0-9a-f]+|\d+)$/i)
      if (immMatch) {
        const v = txt.startsWith('0x') || txt.startsWith('0X') ? parseInt(txt, 16) : parseInt(txt, 10)
        addr += t.sign * v
        continue
      }
      return null
    }

    addr = (addr >>> 0)
    return { addr, size }
  }

  getValue(op: string): number {
    let s = this.toLower(this.trim(op))
    // strip optional size prefix for immediates or memory references
    const sizePref = s.match(/^(byte|word|dword)\s+/i)
    if (sizePref) s = this.trim(s.slice(sizePref[0].length))
    // memory operand
    const mem = this.parseMemoryOperand(s) || this.parseMemoryOperand(op)
    if (mem !== null) {
      const { addr: memAddr, size } = mem
      return this.readMemory(memAddr, size)
    }
    if (this.isRegister(s)) {
      this.syncRegisters()
      if (s === 'al') return this.regs['eax'] & 0xFF
      if (s === 'ah') return (this.regs['eax'] >> 8) & 0xFF
      if (s === 'ax') return this.regs['eax'] & 0xFFFF
      return this.regs[s] || 0
    }
    if (s.startsWith('0x')) return parseInt(s,16)
    if (/^-?\d+$/.test(s)) return parseInt(s,10)
    return 0
  }

  // Set value for register or memory operand
  setOperandValue(op: string, val: number) {
    let s = this.toLower(this.trim(op))
    // allow size prefix when writing immediates: "dword 0x123"
    const sizePref = s.match(/^(byte|word|dword)\s+/i)
    if (sizePref) s = this.trim(s.slice(sizePref[0].length))
    const mem = this.parseMemoryOperand(s) || this.parseMemoryOperand(op)
    if (mem !== null) {
      this.writeMemory(mem.addr, val, mem.size)
      return
    }
    this.setValue(op, val)
  }

  readMemory(addr: number, size: number) {
    if (addr < 0 || addr >= this.memory.length) return 0
    let v = 0
    for (let i = 0; i < size; i++) {
      if (addr + i < this.memory.length) v |= (this.memory[addr + i] << (8 * i))
    }
    // Sign-extend? Return unsigned value; higher-level ops decide signedness
    return v >>> 0
  }

  writeMemory(addr: number, val: number, size: number) {
    const v = val >>> 0
    for (let i = 0; i < size; i++) {
      if (addr + i < this.memory.length) this.memory[addr + i] = (v >> (8 * i)) & 0xFF
    }
  }

  // Determine operand size in bytes (register, memory with size prefix)
  operandSize(op: string): number {
    const s = this.trim(op).toLowerCase()
    const mem = this.parseMemoryOperand(op)
    if (mem) return mem.size
    // registers
    if (s === 'al' || s === 'ah' || s === 'bl' || s === 'bh' || s === 'cl' || s === 'ch' || s === 'dl' || s === 'dh') return 1
    if (s === 'ax' || s === 'bx' || s === 'cx' || s === 'dx' || s === 'si' || s === 'di' || s === 'sp' || s === 'bp') return 2
    return 4
  }

  // Update flags for arithmetic operations given operand size in bytes
  updateArithmeticFlags(a: number, b: number, result: number, size: number, isSub: boolean) {
    const bits = size * 8
    const mask = (bits >= 32) ? 0xFFFFFFFF : ((1 << bits) - 1)
    const signBit = 1 << (bits - 1)
    const ra = a & mask
    const rb = b & mask
    const rr = result & mask

    // compute full (unmasked) result for carry detection
    const full = isSub ? ((a >>> 0) - (b >>> 0)) : ((a >>> 0) + (b >>> 0))

    // Carry flag
    if (!isSub) this.CF = (full > mask) ? 1 : 0
    else this.CF = (full < 0) ? 1 : 0

    // Overflow
    if (!isSub) {
      this.OF = (((~(ra ^ rb) & (ra ^ rr)) & signBit) !== 0) ? 1 : 0
    } else {
      this.OF = (((ra ^ rb) & (ra ^ rr) & signBit) !== 0) ? 1 : 0
    }

    // Zero and Sign
    this.ZF = (rr === 0) ? 1 : 0
    this.SF = ((rr & signBit) !== 0) ? 1 : 0

    // Parity: number of set bits in low byte is even
    const lowByte = rr & 0xFF
    let parity = 0
    for (let i = 0; i < 8; i++) parity += (lowByte >> i) & 1
    this.PF = (parity % 2 === 0) ? 1 : 0

    // Auxiliary flag: carry from bit 3 to bit 4
    this.AF = (((ra ^ rb ^ rr) & 0x10) !== 0) ? 1 : 0
  }

  setValue(op: string, val: number) {
    const s = this.toLower(this.trim(op))
    if (!this.isRegister(s)) return
    val = val | 0
    if (s === 'al') { this.regs['eax'] = (this.regs['eax'] & 0xFFFFFF00) | (val & 0xFF); this.regs['al']=val&0xFF }
    else if (s === 'ah') { this.regs['eax'] = (this.regs['eax'] & 0xFFFF00FF) | ((val&0xFF)<<8); this.regs['ah']=val&0xFF }
    else if (s === 'ax') { this.regs['eax'] = (this.regs['eax'] & 0xFFFF0000) | (val & 0xFFFF); this.regs['ax']=val&0xFFFF }
    else { this.regs[s] = val >>> 0 }
    this.syncRegisters()
  }

  syncRegisters() {
    this.regs['ax'] = this.regs['eax'] & 0xFFFF
    this.regs['al'] = this.regs['eax'] & 0xFF
    this.regs['ah'] = (this.regs['eax'] >> 8) & 0xFF
    this.regs['bx'] = this.regs['ebx'] & 0xFFFF
    this.regs['cx'] = this.regs['ecx'] & 0xFFFF
    this.regs['dx'] = this.regs['edx'] & 0xFFFF
  }

  executeInstruction(instr: string) {
    const tokens = this.tokenize(instr)
    if (tokens.length === 0) return
    const op = tokens[0]
    if (op === 'mov' && tokens.length===3) { this.setOperandValue(tokens[1], this.getValue(tokens[2])) }
    else if (op === 'add' && tokens.length===3) {
      const sz = this.operandSize(tokens[1])
      const a = this.getValue(tokens[1])
      const b = this.getValue(tokens[2])
      const res = (a + b) >>> 0
      this.setOperandValue(tokens[1], res)
      this.updateArithmeticFlags(a, b, res, sz, false)
    }
    else if (op === 'sub' && tokens.length===3) {
      const sz = this.operandSize(tokens[1])
      const a = this.getValue(tokens[1])
      const b = this.getValue(tokens[2])
      const res = (a - b) >>> 0
      this.setOperandValue(tokens[1], res)
      this.updateArithmeticFlags(a, b, res, sz, true)
    }
    else if (op === 'inc' && tokens.length===2) {
      const sz = this.operandSize(tokens[1])
      const a = this.getValue(tokens[1])
      const res = (a + 1) >>> 0
      this.setOperandValue(tokens[1], res)
      this.updateArithmeticFlags(a, 1, res, sz, false)
    }
    else if (op === 'dec' && tokens.length===2) {
      const sz = this.operandSize(tokens[1])
      const a = this.getValue(tokens[1])
      const res = (a - 1) >>> 0
      this.setOperandValue(tokens[1], res)
      this.updateArithmeticFlags(a, 1, res, sz, true)
    }
    else if (op === 'mul' && tokens.length===2) {
      const a = this.getValue('eax')
      const b = this.getValue(tokens[1])
      const res = (a * b) >>> 0
      this.regs['eax'] = res & 0xFFFFFFFF
      // set flags: CF/OF set if high-order of result non-zero for 32-bit
      this.CF = this.OF = ((a * b) > 0xFFFFFFFF) ? 1 : 0
    }
    else if (op === 'div' && tokens.length===2) {
      const d = this.getValue(tokens[1])
      if (d===0) { this.running=false; }
      else {
        const dividend = this.getValue('eax')
        const q = Math.floor(dividend / d)
        const rem = dividend % d
        this.regs['eax'] = q >>> 0
        this.regs['edx'] = rem >>> 0
      }
    }
    else if (op === 'and' && tokens.length===3) { this.setValue(tokens[1], this.getValue(tokens[1]) & this.getValue(tokens[2])) }
    else if (op === 'or' && tokens.length===3) { this.setValue(tokens[1], this.getValue(tokens[1]) | this.getValue(tokens[2])) }
    else if (op === 'xor' && tokens.length===3) { this.setValue(tokens[1], this.getValue(tokens[1]) ^ this.getValue(tokens[2])) }
    else if (op === 'not' && tokens.length===2) { this.setValue(tokens[1], ~this.getValue(tokens[1])) }
    else if (op === 'shl' && tokens.length===3) { this.setValue(tokens[1], this.getValue(tokens[1]) << this.getValue(tokens[2])) }
    else if (op === 'shr' && tokens.length===3) { this.setValue(tokens[1], this.getValue(tokens[1]) >>> this.getValue(tokens[2])) }
    else if (op === 'cmp' && tokens.length===3) { const r = this.getValue(tokens[1]) - this.getValue(tokens[2]); this.regs['__zf'] = (r===0) ? 1 : 0; this.regs['__sf'] = (r<0)?1:0 }
    else if ((op === 'jmp' || op==='je' || op==='jne') && tokens.length===2) {
      const label = this.toLower(tokens[1])
      if (op === 'jmp' && label in this.labels) { this.pc = this.labels[label]; return }
      if (op === 'je' && (this.regs['__zf']===1) && label in this.labels) { this.pc = this.labels[label]; return }
      if (op === 'jne' && (this.regs['__zf']!==1) && label in this.labels) { this.pc = this.labels[label]; return }
    }
    else if (op === 'push' && tokens.length===2) { this.regs['esp'] = (this.regs['esp'] - 4) >>> 0; const addr = this.regs['esp']; const v = this.getValue(tokens[1]); if (addr+3 < this.memory.length) { this.memory[addr]=v&0xFF; this.memory[addr+1]=(v>>8)&0xFF; this.memory[addr+2]=(v>>16)&0xFF; this.memory[addr+3]=(v>>24)&0xFF } }
    else if (op === 'pop' && tokens.length===2) { const addr = this.regs['esp']; if (addr+3 < this.memory.length) { const v = this.memory[addr] | (this.memory[addr+1]<<8) | (this.memory[addr+2]<<16) | (this.memory[addr+3]<<24); this.setValue(tokens[1], v) } this.regs['esp'] = (this.regs['esp'] + 4) >>> 0 }
    else if (op === 'call' && tokens.length===2) { this.regs['esp'] = (this.regs['esp'] - 4) >>> 0; const ret = this.pc + 1; const a = this.regs['esp']; if (a+3 < this.memory.length) { this.memory[a]=ret&0xFF; this.memory[a+1]=(ret>>8)&0xFF; this.memory[a+2]=(ret>>16)&0xFF; this.memory[a+3]=(ret>>24)&0xFF } const lbl = this.toLower(tokens[1]); if (lbl in this.labels) { this.pc = this.labels[lbl]; return } }
    else if (op === 'ret') { const a = this.regs['esp']; if (a+3 < this.memory.length) { const ret = this.memory[a] | (this.memory[a+1]<<8) | (this.memory[a+2]<<16) | (this.memory[a+3]<<24); this.regs['esp'] = (this.regs['esp'] + 4) >>> 0; this.pc = ret; return } }
    else if (op === 'print' && tokens.length===2) { this.output += String(this.getValue(tokens[1])); }
    else if (op === 'printc' && tokens.length===2) { this.output += String.fromCharCode(this.getValue(tokens[1]) & 0xFF) }
    else if (op === 'nop') {}
    else if (op === 'hlt' || op === 'halt') { this.running = false; return }
    else {
      // unknown: ignore
    }
    this.pc++
  }

  step(): boolean {
    if (!this.running) return false
    if (this.pc >= this.instructions.length) { this.running = false; return false }
    this.executeInstruction(this.instructions[this.pc])
    return this.running && this.pc < this.instructions.length
  }

  run() {
    while (this.running && this.pc < this.instructions.length) this.step()
  }

  getRegisters() { return {...this.regs} }
  getOutput() { return this.output }
}

export default Simulator
