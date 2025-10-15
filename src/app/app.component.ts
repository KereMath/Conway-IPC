import { Component, ViewChild, OnInit, AfterViewInit } from '@angular/core';
import { CommonModule } from '@angular/common';
import { FormsModule } from '@angular/forms';
import { DrawCanvasComponent, Pattern } from './draw-canvas.component';
import { SimulationViewComponent } from './simulation-view.component';
import { ConwayService } from './conway.service';
import { Subscription } from 'rxjs';

@Component({
  selector: 'app-root',
  standalone: true,
  imports: [CommonModule, FormsModule, DrawCanvasComponent, SimulationViewComponent],
  template: `
    <div class="app-container">
      <header>
        <h1>Conway's Game of Life</h1>
        <p class="subtitle">Inter-Process Communication Demo (C + Fork/Pipe)</p>
      </header>

      <div class="main-content">
        <div class="left-panel">
          <app-draw-canvas #drawCanvas></app-draw-canvas>

          <div class="control-panel">
            <h3>Controls</h3>
            <button
              (click)="loadPattern()"
              [disabled]="isRunning"
              class="btn btn-primary">
              Load Pattern to Grid
            </button>
            <button
              (click)="step()"
              [disabled]="isRunning || !patternLoaded"
              class="btn btn-step">
              ▶ Step (Next Generation)
            </button>
            <button
              (click)="autoRun()"
              [disabled]="!patternLoaded"
              class="btn btn-auto">
              {{ isRunning ? '⏸ Stop Auto' : '▶▶ Start Auto' }}
            </button>
            <button
              (click)="reset()"
              class="btn btn-danger">
              Reset
            </button>

            <div class="speed-control">
              <label>Speed (delay between steps):</label>
              <input
                type="range"
                min="50"
                max="1000"
                step="50"
                [(ngModel)]="tickInterval"
                [disabled]="isRunning">
              <span>{{ tickInterval }}ms</span>
              <small style="display: block; color: #888; margin-top: 5px;">
                50ms = Very Fast | 200ms = Fast | 500ms = Normal | 1000ms = Slow
              </small>
            </div>

            <div class="info-box">
              <h4>How it works:</h4>
              <ul>
                <li>Each cell is a separate C process</li>
                <li>Processes communicate via pipes</li>
                <li>Total: <strong>{{ gridSize * gridSize }} processes</strong></li>
                <li>IPC: <strong>fork()</strong> and <strong>pipe()</strong></li>
              </ul>
            </div>
          </div>
        </div>

        <div class="right-panel">
          <app-simulation-view
            #simulationView
            [gridSize]="gridSize">
          </app-simulation-view>
        </div>
      </div>
    </div>
  `,
  styles: [`
    .app-container {
      max-width: 1400px;
      margin: 0 auto;
      padding: 20px;
    }

    header {
      text-align: center;
      color: white;
      margin-bottom: 30px;
    }

    h1 {
      font-size: 48px;
      margin: 0;
      text-shadow: 2px 2px 4px rgba(0, 0, 0, 0.3);
    }

    .subtitle {
      font-size: 18px;
      margin: 10px 0 0 0;
      opacity: 0.9;
    }

    .main-content {
      display: grid;
      grid-template-columns: 1fr 1fr;
      gap: 30px;
    }

    @media (max-width: 900px) {
      .main-content {
        grid-template-columns: 1fr;
      }
    }

    .left-panel, .right-panel {
      display: flex;
      flex-direction: column;
      gap: 20px;
    }

    .control-panel {
      background: white;
      border-radius: 10px;
      padding: 20px;
      box-shadow: 0 10px 30px rgba(0, 0, 0, 0.2);
    }

    h3 {
      margin: 0 0 15px 0;
      color: #333;
      font-size: 20px;
    }

    .btn {
      padding: 12px 24px;
      border: none;
      border-radius: 5px;
      cursor: pointer;
      font-size: 14px;
      font-weight: 600;
      margin-right: 10px;
      margin-bottom: 10px;
      transition: all 0.3s ease;
    }

    .btn:disabled {
      opacity: 0.5;
      cursor: not-allowed;
    }

    .btn-primary {
      background: #2ecc71;
      color: white;
    }

    .btn-primary:hover:not(:disabled) {
      background: #27ae60;
      transform: translateY(-2px);
      box-shadow: 0 4px 12px rgba(46, 204, 113, 0.4);
    }

    .btn-secondary {
      background: #e74c3c;
      color: white;
    }

    .btn-secondary:hover:not(:disabled) {
      background: #c0392b;
      transform: translateY(-2px);
      box-shadow: 0 4px 12px rgba(231, 76, 60, 0.4);
    }

    .btn-step {
      background: #3498db;
      color: white;
      font-size: 16px;
    }

    .btn-step:hover:not(:disabled) {
      background: #2980b9;
      transform: translateY(-2px);
      box-shadow: 0 4px 12px rgba(52, 152, 219, 0.4);
    }

    .btn-auto {
      background: #9b59b6;
      color: white;
    }

    .btn-auto:hover:not(:disabled) {
      background: #8e44ad;
      transform: translateY(-2px);
      box-shadow: 0 4px 12px rgba(155, 89, 182, 0.4);
    }

    .btn-danger {
      background: #95a5a6;
      color: white;
    }

    .btn-danger:hover:not(:disabled) {
      background: #7f8c8d;
      transform: translateY(-2px);
      box-shadow: 0 4px 12px rgba(149, 165, 166, 0.4);
    }

    .speed-control {
      margin-top: 20px;
      padding-top: 20px;
      border-top: 1px solid #eee;
    }

    .speed-control label {
      display: block;
      margin-bottom: 10px;
      font-weight: 600;
      color: #555;
    }

    .speed-control input[type="range"] {
      width: 100%;
      margin-bottom: 10px;
    }

    .speed-control span {
      color: #667eea;
      font-weight: 600;
    }

    .info-box {
      margin-top: 20px;
      padding: 15px;
      background: #f8f9fa;
      border-radius: 5px;
      border-left: 4px solid #667eea;
    }

    .info-box h4 {
      margin: 0 0 10px 0;
      color: #667eea;
      font-size: 16px;
    }

    .info-box ul {
      margin: 0;
      padding-left: 20px;
    }

    .info-box li {
      margin-bottom: 5px;
      color: #555;
      font-size: 14px;
    }

    .info-box strong {
      color: #667eea;
    }
  `]
})
export class AppComponent implements AfterViewInit {
  @ViewChild('drawCanvas') drawCanvas!: DrawCanvasComponent;
  @ViewChild('simulationView') simulationView!: SimulationViewComponent;

  isRunning = false;
  patternLoaded = false;
  tickInterval = 200;
  gridSize = 20;

  private autoTickSubscription?: Subscription;

  constructor(private conwayService: ConwayService) {}

  ngAfterViewInit() {
    // Load initial state when view is ready
    setTimeout(() => {
      this.conwayService.getState().subscribe(state => {
        this.simulationView.updateState(state);
      });
    }, 100);
  }

  loadPattern() {
    // Get pattern from draw canvas
    const pattern = this.drawCanvas.getPattern();

    if (pattern.cells.length === 0) {
      alert('Please draw a pattern first!');
      return;
    }

    // Clear grid first
    this.conwayService.clear().subscribe(() => {
      // Set initial pattern
      let completed = 0;
      const total = pattern.cells.length;

      pattern.cells.forEach(cell => {
        this.conwayService.setCell(cell.x, cell.y, true).subscribe(() => {
          completed++;

          // When all cells are set, show initial state
          if (completed === total) {
            this.conwayService.getState().subscribe(state => {
              this.simulationView.updateState(state);
              this.patternLoaded = true;
            });
          }
        });
      });
    });
  }

  autoRun() {
    if (this.isRunning) {
      // Stop auto mode
      this.isRunning = false;
      this.autoTickSubscription?.unsubscribe();
    } else {
      // Start auto mode
      this.isRunning = true;
      this.autoTickSubscription = this.conwayService
        .autoTick(this.tickInterval)
        .subscribe(state => {
          this.simulationView.updateState(state);
        });
    }
  }

  step() {
    this.conwayService.tick().subscribe(() => {
      this.conwayService.getState().subscribe(state => {
        this.simulationView.updateState(state);
      });
    });
  }

  reset() {
    this.isRunning = false;
    this.patternLoaded = false;
    this.autoTickSubscription?.unsubscribe();

    this.conwayService.clear().subscribe(() => {
      this.conwayService.getState().subscribe(state => {
        this.simulationView.updateState(state);
      });
    });
  }
}
