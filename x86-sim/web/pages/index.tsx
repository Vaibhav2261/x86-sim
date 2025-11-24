import { useState, useRef } from 'react'
import dynamic from 'next/dynamic'
import Simulator from '../src/simulator/simulator'

const defaultAsm = `; Hello world using printc\nmov al, 72\nprintc al\nmov al, 101\nprintc al\nmov al, 108\nprintc al\nprintc al\nmov al, 111\nprintc al\nmov al, 33\nprintc al\nhlt`

export default function Home() {
  const simRef = useRef<Simulator | null>(null)
  const [asm, setAsm] = useState(defaultAsm)
  const [output, setOutput] = useState('')
  const [regs, setRegs] = useState<Record<string, number>>({})

  function initSim() {
    simRef.current = new Simulator()
    simRef.current.loadProgram(asm)
    setRegs(simRef.current.getRegisters())
    setOutput(simRef.current.getOutput())
  }

  function runAll() {
    if (!simRef.current) initSim()
    simRef.current!.run()
    setRegs(simRef.current!.getRegisters())
    setOutput(simRef.current!.getOutput())
  }

  function step() {
    if (!simRef.current) initSim()
    simRef.current!.step()
    setRegs(simRef.current!.getRegisters())
    setOutput(simRef.current!.getOutput())
  }

  function reset() {
    simRef.current = null
    setRegs({})
    setOutput('')
  }

  return (
    <div style={{fontFamily:'system-ui,Segoe UI,Helvetica,Arial',padding:20}}>
      <h1>x86-sim (web)</h1>
      <div style={{display:'flex',gap:16}}>
        <div style={{flex:1}}>
          <h3>Assembly</h3>
          <textarea value={asm} onChange={e=>setAsm(e.target.value)} style={{width:'100%',height:320,fontFamily:'monospace'}} />
          <div style={{marginTop:8}}>
            <button onClick={initSim} style={{marginRight:8}}>Load</button>
            <button onClick={runAll} style={{marginRight:8}}>Run</button>
            <button onClick={step} style={{marginRight:8}}>Step</button>
            <button onClick={reset}>Reset</button>
          </div>
        </div>

        <div style={{width:360}}>
          <h3>Output</h3>
          <pre style={{background:'#111',color:'#afa',padding:8,minHeight:120}}>{output}</pre>

          <h3>Registers</h3>
          <div style={{fontFamily:'monospace',fontSize:13}}>
            {Object.keys(regs).length === 0 ? <div style={{color:'#666'}}>No registers yet. Load or run the program.</div> : (
              <table style={{width:'100%'}}>
                <tbody>
                  {Object.entries(regs).map(([k,v])=> (
                    <tr key={k}><td style={{width:80}}>{k}</td><td>{v.toString()}</td><td style={{color:'#666'}}>{'0x'+(v>>>0).toString(16)}</td></tr>
                  ))}
                </tbody>
              </table>
            )}
          </div>
        </div>
      </div>
      <footer style={{marginTop:20,fontSize:13,color:'#666'}}>This is a lightweight, educational x86-like simulator ported to TypeScript. Use `print`/`printc` and simple instructions. For full x86 semantics consider a WASM build of the C++ core.</footer>
    </div>
  )
}
