import { Component, OnInit, OnDestroy, ViewChild, ElementRef, Input } from '@angular/core';
import { CommonModule } from '@angular/common';
import { ConwayService, GridState } from './conway.service';
import { Subscription } from 'rxjs';

@Component({
  selector: 'app-simulation-view',
  standalone: true,
  imports: [CommonModule],
  template: `
    <div class="simulation-container">
      <h2>Simulation (IPC Processes)</h2>
      <div class="info">
        <span class="badge">Generation: {{ generation }}</span>
        <span class="badge">Alive: {{ aliveCount }}</span>
        <span class="badge processes">Processes: {{ processCount }}</span>
      </div>
      <canvas
        #canvas
        [width]="width"
        [height]="height"
      ></canvas>
      <div class="legend">
        <div class="legend-item">
          <div class="legend-box alive"></div>
          <span>Alive Cell (Process)</span>
        </div>
        <div class="legend-item">
          <div class="legend-box dead"></div>
          <span>Dead Cell (Process)</span>
        </div>
      </div>
    </div>
  `,
  styles: [`
    .simulation-container {
      background: white;
      border-radius: 10px;
      padding: 20px;
      box-shadow: 0 10px 30px rgba(0, 0, 0, 0.2);
    }

    h2 {
      margin: 0 0 15px 0;
      color: #333;
      font-size: 24px;
    }

    .info {
      display: flex;
      gap: 10px;
      margin-bottom: 15px;
      flex-wrap: wrap;
    }

    .badge {
      background: #ecf0f1;
      padding: 8px 15px;
      border-radius: 20px;
      font-size: 14px;
      font-weight: 600;
      color: #555;
    }

    .badge.processes {
      background: #667eea;
      color: white;
    }

    canvas {
      border: 2px solid #ddd;
      display: block;
      background: #fafafa;
    }

    .legend {
      margin-top: 15px;
      display: flex;
      gap: 20px;
      font-size: 14px;
    }

    .legend-item {
      display: flex;
      align-items: center;
      gap: 8px;
    }

    .legend-box {
      width: 20px;
      height: 20px;
      border: 1px solid #ddd;
      border-radius: 3px;
    }

    .legend-box.alive {
      background: #2ecc71;
    }

    .legend-box.dead {
      background: #ecf0f1;
    }
  `]
})
export class SimulationViewComponent implements OnInit, OnDestroy {
  @ViewChild('canvas', { static: true }) canvasRef!: ElementRef<HTMLCanvasElement>;
  @Input() gridSize = 20;

  width = 400;
  height = 400;
  cellSize = this.width / this.gridSize;

  generation = 0;
  aliveCount = 0;
  processCount = 0;

  private ctx!: CanvasRenderingContext2D;
  private subscription?: Subscription;

  constructor(private conwayService: ConwayService) {}

  ngOnInit() {
    const canvas = this.canvasRef.nativeElement;
    this.ctx = canvas.getContext('2d')!;
    this.cellSize = this.width / this.gridSize;
    this.processCount = this.gridSize * this.gridSize;
    this.render({ width: this.gridSize, height: this.gridSize, generation: 0, cells: [] });
  }

  ngOnDestroy() {
    this.subscription?.unsubscribe();
  }

  updateState(state: GridState) {
    this.generation = state.generation;
    this.aliveCount = state.cells.length;
    this.render(state);
  }

  private render(state: GridState) {
    this.ctx.clearRect(0, 0, this.width, this.height);

    // Draw grid
    this.ctx.strokeStyle = '#e0e0e0';
    this.ctx.lineWidth = 1;

    for (let i = 0; i <= this.gridSize; i++) {
      this.ctx.beginPath();
      this.ctx.moveTo(i * this.cellSize, 0);
      this.ctx.lineTo(i * this.cellSize, this.height);
      this.ctx.stroke();

      this.ctx.beginPath();
      this.ctx.moveTo(0, i * this.cellSize);
      this.ctx.lineTo(this.width, i * this.cellSize);
      this.ctx.stroke();
    }

    // Draw dead cells (show all processes)
    this.ctx.fillStyle = '#ecf0f1';
    for (let y = 0; y < this.gridSize; y++) {
      for (let x = 0; x < this.gridSize; x++) {
        this.ctx.fillRect(
          x * this.cellSize + 1,
          y * this.cellSize + 1,
          this.cellSize - 2,
          this.cellSize - 2
        );
      }
    }

    // Draw alive cells
    this.ctx.fillStyle = '#2ecc71';
    for (const cell of state.cells) {
      if (cell.x >= 0 && cell.x < this.gridSize && cell.y >= 0 && cell.y < this.gridSize) {
        this.ctx.fillRect(
          cell.x * this.cellSize + 1,
          cell.y * this.cellSize + 1,
          this.cellSize - 2,
          this.cellSize - 2
        );
      }
    }
  }
}
