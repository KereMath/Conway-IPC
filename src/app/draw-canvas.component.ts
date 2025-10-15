import { Component, OnInit, ViewChild, ElementRef, Output, EventEmitter } from '@angular/core';
import { CommonModule } from '@angular/common';

export interface Pattern {
  cells: { x: number; y: number }[];
}

@Component({
  selector: 'app-draw-canvas',
  standalone: true,
  imports: [CommonModule],
  template: `
    <div class="draw-canvas-container">
      <h2>Draw Pattern</h2>
      <canvas
        #canvas
        [width]="width"
        [height]="height"
        (mousedown)="startDrawing($event)"
        (mousemove)="draw($event)"
        (mouseup)="stopDrawing()"
        (mouseleave)="stopDrawing()"
      ></canvas>
      <div class="controls">
        <button (click)="clear()" class="btn btn-secondary">Clear</button>
        <button (click)="toggleMode()" class="btn btn-mode">
          Mode: {{ isEraseMode ? 'Erase' : 'Draw' }}
        </button>
      </div>
    </div>
  `,
  styles: [`
    .draw-canvas-container {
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

    canvas {
      border: 2px solid #ddd;
      cursor: crosshair;
      display: block;
      background: #fafafa;
    }

    .controls {
      margin-top: 15px;
      display: flex;
      gap: 10px;
    }

    .btn {
      padding: 10px 20px;
      border: none;
      border-radius: 5px;
      cursor: pointer;
      font-size: 14px;
      font-weight: 600;
      transition: all 0.3s ease;
    }

    .btn-secondary {
      background: #e74c3c;
      color: white;
    }

    .btn-secondary:hover {
      background: #c0392b;
      transform: translateY(-2px);
      box-shadow: 0 4px 12px rgba(231, 76, 60, 0.4);
    }

    .btn-mode {
      background: #3498db;
      color: white;
    }

    .btn-mode:hover {
      background: #2980b9;
      transform: translateY(-2px);
      box-shadow: 0 4px 12px rgba(52, 152, 219, 0.4);
    }
  `]
})
export class DrawCanvasComponent implements OnInit {
  @ViewChild('canvas', { static: true }) canvasRef!: ElementRef<HTMLCanvasElement>;
  @Output() patternChange = new EventEmitter<Pattern>();

  width = 400;
  height = 400;
  gridSize = 20;
  cellSize = this.width / this.gridSize;

  private ctx!: CanvasRenderingContext2D;
  private isDrawing = false;
  private grid: boolean[][] = [];
  isEraseMode = false;

  ngOnInit() {
    const canvas = this.canvasRef.nativeElement;
    this.ctx = canvas.getContext('2d')!;

    // Initialize grid
    for (let y = 0; y < this.gridSize; y++) {
      this.grid[y] = [];
      for (let x = 0; x < this.gridSize; x++) {
        this.grid[y][x] = false;
      }
    }

    this.render();
  }

  startDrawing(event: MouseEvent) {
    this.isDrawing = true;
    this.draw(event);
  }

  stopDrawing() {
    this.isDrawing = false;
  }

  draw(event: MouseEvent) {
    if (!this.isDrawing) return;

    const rect = this.canvasRef.nativeElement.getBoundingClientRect();
    const x = Math.floor((event.clientX - rect.left) / this.cellSize);
    const y = Math.floor((event.clientY - rect.top) / this.cellSize);

    if (x >= 0 && x < this.gridSize && y >= 0 && y < this.gridSize) {
      this.grid[y][x] = !this.isEraseMode;
      this.render();
      this.emitPattern();
    }
  }

  clear() {
    for (let y = 0; y < this.gridSize; y++) {
      for (let x = 0; x < this.gridSize; x++) {
        this.grid[y][x] = false;
      }
    }
    this.render();
    this.emitPattern();
  }

  toggleMode() {
    this.isEraseMode = !this.isEraseMode;
  }

  private render() {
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

    // Draw cells
    this.ctx.fillStyle = '#667eea';
    for (let y = 0; y < this.gridSize; y++) {
      for (let x = 0; x < this.gridSize; x++) {
        if (this.grid[y][x]) {
          this.ctx.fillRect(
            x * this.cellSize + 1,
            y * this.cellSize + 1,
            this.cellSize - 2,
            this.cellSize - 2
          );
        }
      }
    }
  }

  private emitPattern() {
    const cells: { x: number; y: number }[] = [];
    for (let y = 0; y < this.gridSize; y++) {
      for (let x = 0; x < this.gridSize; x++) {
        if (this.grid[y][x]) {
          cells.push({ x, y });
        }
      }
    }
    this.patternChange.emit({ cells });
  }

  getPattern(): Pattern {
    const cells: { x: number; y: number }[] = [];
    for (let y = 0; y < this.gridSize; y++) {
      for (let x = 0; x < this.gridSize; x++) {
        if (this.grid[y][x]) {
          cells.push({ x, y });
        }
      }
    }
    return { cells };
  }
}
