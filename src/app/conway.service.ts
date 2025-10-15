import { Injectable } from '@angular/core';
import { HttpClient } from '@angular/common/http';
import { Observable, interval, switchMap, startWith } from 'rxjs';

export interface Cell {
  x: number;
  y: number;
}

export interface GridState {
  width: number;
  height: number;
  generation: number;
  cells: Cell[];
}

@Injectable({
  providedIn: 'root'
})
export class ConwayService {
  private apiUrl = '/api';

  constructor(private http: HttpClient) {}

  getState(): Observable<GridState> {
    return this.http.get<GridState>(`${this.apiUrl}/state`);
  }

  setCell(x: number, y: number, alive: boolean): Observable<any> {
    return this.http.post(`${this.apiUrl}/set`, { x, y, alive: alive ? 1 : 0 });
  }

  tick(): Observable<any> {
    return this.http.post(`${this.apiUrl}/tick`, {});
  }

  clear(): Observable<any> {
    return this.http.post(`${this.apiUrl}/clear`, {});
  }

  // Auto-tick at specified interval (milliseconds)
  autoTick(intervalMs: number): Observable<GridState> {
    return interval(intervalMs).pipe(
      startWith(0),
      switchMap(() => this.tick()),
      switchMap(() => this.getState())
    );
  }
}
