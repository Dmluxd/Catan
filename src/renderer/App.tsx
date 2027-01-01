const terrain = ["forest","hills","fields","pasture","mountains","pasture","forest","hills","fields","desert","forest","mountains","pasture","fields","hills","forest","pasture","fields","mountains"];
const numbers = ["5","9","4","10","6","3","11","8","2","","12","4","9","5","10","6","3","11","8"];
export default function App() {
  return <main className="shell">
    <header className="topbar"><div className="brand"><b>C</b><span>CATAN<small>ISLANDS</small></span></div><div className="connection"><i/> SERVER NOT CONNECTED</div></header>
    <section className="welcome"><div className="eyebrow">MULTIPLAYER STRATEGY</div><h1>Build your<br/><em>own legacy.</em></h1><p>Gather resources, forge alliances, and claim the island. Your next great game starts here.</p><div className="actions"><button disabled>CREATE GAME ↗</button><button disabled>JOIN GAME</button></div><div className="status">FOUNDATION BUILD · GAME SERVER IN PROGRESS</div></section>
    <section className="board"><div className="board-label">THE ISLAND <small>19 TERRITORIES · 54 VERTICES · 72 EDGES</small></div><div className="hexes">{terrain.map((t,i)=><div className={'hex '+t} key={i}>{t==='desert'?'✦':numbers[i]}</div>)}</div><div className="legend">FOREST　 HILLS　 FIELDS　 PASTURE　 MOUNTAINS　 DESERT</div></section>
    <footer>AUTHORITATIVE MULTIPLAYER ARCHITECTURE · TCP CLIENT / SERVER</footer>
  </main>;
}
