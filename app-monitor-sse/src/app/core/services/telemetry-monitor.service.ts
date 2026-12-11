import { HttpClient } from '@angular/common/http';
import { DestroyRef, Injectable, computed, inject, signal } from '@angular/core';
import { Subscription } from 'rxjs';
import { environment } from '../../../environments/environment';
import {
  API_ENDPOINTS,
  DEFAULT_THRESHOLD_CONFIG,
  MAX_ALERTS_HISTORY,
  RECONNECT_CONFIG,
  SSE_EVENT_NAMES,
} from '../constants/contracts.constants';
import {
  AlertRecord,
  BannerSeverity,
  SseConnectionState,
  SystemStateResponse,
  SystemStatus,
  TelemetryRecord,
  TelemetrySsePayload,
  ThresholdConfig,
} from '../models/monitor.model';

@Injectable({ providedIn: 'root' })
export class TelemetryMonitorService {
  private readonly http = inject(HttpClient);
  private readonly destroyRef = inject(DestroyRef);

  private readonly _connectionState = signal<SseConnectionState>('DISCONNECTED');
  private readonly _reconnectAttempt = signal<number>(0);
  private readonly _nextReconnectDelayMs = signal<number | null>(null);
  private readonly _systemStatus = signal<SystemStatus>('OK');
  private readonly _latestTelemetry = signal<TelemetryRecord | null>(null);
  private readonly _lastReceivedAt = signal<string | null>(null);
  private readonly _activeAlert = signal<AlertRecord | null>(null);
  private readonly _alerts = signal<AlertRecord[]>([]);
  private readonly _config = signal<ThresholdConfig>({ ...DEFAULT_THRESHOLD_CONFIG });
  private readonly _isLoadingState = signal<boolean>(false);
  private readonly _lastError = signal<string | null>(null);
  private readonly _maxAlerts = signal<number>(MAX_ALERTS_HISTORY);

  readonly connectionState = this._connectionState.asReadonly();
  readonly reconnectAttempt = this._reconnectAttempt.asReadonly();
  readonly nextReconnectDelayMs = this._nextReconnectDelayMs.asReadonly();
  readonly systemStatus = this._systemStatus.asReadonly();
  readonly latestTelemetry = this._latestTelemetry.asReadonly();
  readonly lastReceivedAt = this._lastReceivedAt.asReadonly();
  readonly activeAlert = this._activeAlert.asReadonly();
  readonly alerts = this._alerts.asReadonly();
  readonly config = this._config.asReadonly();
  readonly isLoadingState = this._isLoadingState.asReadonly();
  readonly lastError = this._lastError.asReadonly();
  readonly maxAlerts = this._maxAlerts.asReadonly();

  readonly isConnected = computed(() => this._connectionState() === 'CONNECTED');
  readonly hasTelemetry = computed(() => this._latestTelemetry() !== null);
  readonly isEmergencyBrakeActive = computed(
    () => this._latestTelemetry()?.emergencyBrake ?? false,
  );
  readonly absTiltDeg = computed(() => {
    const telemetry = this._latestTelemetry();
    return telemetry ? Math.abs(telemetry.estimatedTiltDeg) : 0;
  });
  readonly peakGyroDps = computed(() => {
    const telemetry = this._latestTelemetry();
    if (!telemetry) {
      return 0;
    }
    return Math.max(
      Math.abs(telemetry.gyroX),
      Math.abs(telemetry.gyroY),
      Math.abs(telemetry.gyroZ),
    );
  });
  readonly warningCount = computed(
    () => this._alerts().filter((item) => item.severity === 'WARNING').length,
  );
  readonly criticalAlertCount = computed(
    () => this._alerts().filter((item) => item.severity === 'ALERT').length,
  );
  readonly effectiveStatus = computed<SystemStatus>(() =>
    this.isEmergencyBrakeActive() ? 'ALERT' : this._systemStatus(),
  );
  readonly bannerSeverity = computed<BannerSeverity>(() => {
    const status = this.effectiveStatus();
    if (status === 'ALERT') {
      return 'ALERT';
    }
    if (status === 'WARNING') {
      return 'WARNING';
    }
    return 'NONE';
  });

  private eventSource: EventSource | null = null;
  private reconnectTimer: ReturnType<typeof setTimeout> | null = null;
  private stateRequestSub: Subscription | null = null;
  private destroyed = false;
  private manuallyDisconnected = false;

  private onOpenHandler: (() => void) | null = null;
  private onErrorHandler: (() => void) | null = null;
  private onTelemetryHandler: ((event: MessageEvent<string>) => void) | null = null;
  private onWarningHandler: ((event: MessageEvent<string>) => void) | null = null;
  private onAlertHandler: ((event: MessageEvent<string>) => void) | null = null;

  constructor() {
    this.destroyRef.onDestroy(() => {
      this.destroyed = true;
      this.disconnect();
    });
  }

  start(): void {
    if (this.destroyed) {
      return;
    }
    this.manuallyDisconnected = false;
    this.fetchInitialState();
    this.openEventSource(false);
  }

  reconnectNow(): void {
    if (this.destroyed) {
      return;
    }
    this.manuallyDisconnected = false;
    this._reconnectAttempt.set(0);
    this._nextReconnectDelayMs.set(null);
    this._lastError.set(null);
    this.fetchInitialState();
    this.openEventSource(false);
  }

  fetchInitialState(): void {
    if (this.destroyed) {
      return;
    }

    this.stateRequestSub?.unsubscribe();
    this._isLoadingState.set(true);

    const url = `${environment.apiBaseUrl}${API_ENDPOINTS.STATE}`;
    this.stateRequestSub = this.http.get<SystemStateResponse>(url).subscribe({
      next: (state) => {
        if (this.destroyed) {
          return;
        }
        const boundedAlerts = Array.isArray(state.alerts)
          ? state.alerts.slice(0, MAX_ALERTS_HISTORY)
          : [];

        this._systemStatus.set(state.status ?? 'OK');
        this._latestTelemetry.set(state.latestTelemetry ?? null);
        this._alerts.set(boundedAlerts);
        this._config.set(state.config ?? { ...DEFAULT_THRESHOLD_CONFIG });
        this._maxAlerts.set(state.maxAlerts ?? MAX_ALERTS_HISTORY);

        if (state.status === 'ALERT' || state.status === 'WARNING') {
          const matchingAlert =
            boundedAlerts.find((item) => item.severity === state.status) ??
            boundedAlerts[0] ??
            null;
          this._activeAlert.set(matchingAlert);
        } else {
          this._activeAlert.set(null);
        }

        if (boundedAlerts.length > 0) {
          this._lastReceivedAt.set(boundedAlerts[0].receivedAt);
        } else if (state.latestTelemetry) {
          this._lastReceivedAt.set(
            new Date(state.latestTelemetry.timestamp * 1000).toISOString(),
          );
        }

        this._isLoadingState.set(false);
      },
      error: () => {
        if (this.destroyed) {
          return;
        }
        this._isLoadingState.set(false);
        this._lastError.set(
          'No se pudo sincronizar GET /api/state con el backend.',
        );
      },
    });
  }

  disconnect(): void {
    this.manuallyDisconnected = true;
    this.clearReconnectTimer();
    this.stateRequestSub?.unsubscribe();
    this.stateRequestSub = null;
    this.closeEventSource();
    this._connectionState.set('DISCONNECTED');
    this._nextReconnectDelayMs.set(null);
  }

  private openEventSource(isReconnect: boolean): void {
    if (this.destroyed || this.manuallyDisconnected) {
      return;
    }

    this.clearReconnectTimer();
    this.closeEventSource();

    if (typeof EventSource === 'undefined') {
      this._connectionState.set('ERROR');
      this._lastError.set('EventSource no está disponible en este navegador.');
      return;
    }

    this._connectionState.set(isReconnect ? 'RECONNECTING' : 'CONNECTING');

    const streamUrl = `${environment.apiBaseUrl}${API_ENDPOINTS.EVENTS_STREAM}`;
    const source = new EventSource(streamUrl);
    this.eventSource = source;

    this.onOpenHandler = () => {
      if (this.destroyed || this.eventSource !== source) {
        return;
      }
      this._reconnectAttempt.set(0);
      this._nextReconnectDelayMs.set(null);
      this._lastError.set(null);
      this._connectionState.set('CONNECTED');

      if (isReconnect) {
        this.fetchInitialState();
      }
    };

    this.onErrorHandler = () => {
      if (this.eventSource !== source) {
        return;
      }
      // Close immediately to prevent uncontrolled browser auto-retries and manage backoff cleanly
      this.closeEventSource();

      if (this.destroyed || this.manuallyDisconnected) {
        return;
      }

      const nextAttempt = this._reconnectAttempt() + 1;
      const delay = Math.min(
        RECONNECT_CONFIG.INITIAL_DELAY_MS *
          Math.pow(RECONNECT_CONFIG.BACKOFF_MULTIPLIER, nextAttempt - 1),
        RECONNECT_CONFIG.MAX_DELAY_MS,
      );

      this._reconnectAttempt.set(nextAttempt);
      this._nextReconnectDelayMs.set(delay);
      this._connectionState.set('RECONNECTING');
      this._lastError.set(
        `Stream SSE interrumpido. Reintentando en ${(delay / 1000).toFixed(1)} s...`,
      );

      this.clearReconnectTimer();
      this.reconnectTimer = setTimeout(() => {
        this.reconnectTimer = null;
        if (!this.destroyed && !this.manuallyDisconnected) {
          this.openEventSource(true);
        }
      }, delay);
    };

    this.onTelemetryHandler = (event: MessageEvent<string>) => {
      if (this.destroyed || this.eventSource !== source) {
        return;
      }
      this.handleTelemetryEvent(event.data);
    };

    this.onWarningHandler = (event: MessageEvent<string>) => {
      if (this.destroyed || this.eventSource !== source) {
        return;
      }
      this.handleAlertEvent('WARNING', event.data);
    };

    this.onAlertHandler = (event: MessageEvent<string>) => {
      if (this.destroyed || this.eventSource !== source) {
        return;
      }
      this.handleAlertEvent('ALERT', event.data);
    };

    source.addEventListener('open', this.onOpenHandler);
    source.addEventListener('error', this.onErrorHandler);
    source.addEventListener(SSE_EVENT_NAMES.TELEMETRY, this.onTelemetryHandler);
    source.addEventListener(SSE_EVENT_NAMES.WARNING, this.onWarningHandler);
    source.addEventListener(SSE_EVENT_NAMES.ALERT, this.onAlertHandler);
  }

  private handleTelemetryEvent(rawData: string): void {
    const payload = this.parseJson<TelemetrySsePayload>(rawData);
    if (!payload || typeof payload.distanceCm !== 'number') {
      return;
    }

    const telemetry: TelemetryRecord = {
      distanceCm: payload.distanceCm,
      gyroX: payload.gyroX,
      gyroY: payload.gyroY,
      gyroZ: payload.gyroZ,
      estimatedTiltDeg: payload.estimatedTiltDeg,
      emergencyBrake: Boolean(payload.emergencyBrake),
      timestamp: payload.timestamp,
    };

    this._latestTelemetry.set(telemetry);
    this._systemStatus.set(payload.status);
    this._lastReceivedAt.set(payload.receivedAt ?? new Date().toISOString());

    if (payload.status === 'OK' && !telemetry.emergencyBrake) {
      this._activeAlert.set(null);
    }
  }

  private handleAlertEvent(
    expectedSeverity: 'WARNING' | 'ALERT',
    rawData: string,
  ): void {
    const payload = this.parseJson<AlertRecord>(rawData);
    if (!payload || typeof payload.id !== 'number') {
      return;
    }

    const severity = payload.severity ?? expectedSeverity;
    const normalizedAlert: AlertRecord = {
      ...payload,
      severity,
    };

    this._systemStatus.set(severity);
    this._activeAlert.set(normalizedAlert);
    this._lastReceivedAt.set(normalizedAlert.receivedAt ?? new Date().toISOString());

    if (normalizedAlert.telemetry) {
      this._latestTelemetry.set(normalizedAlert.telemetry);
    }

    this._alerts.update((current) => {
      const deduplicated = current.filter((item) => item.id !== normalizedAlert.id);
      return [normalizedAlert, ...deduplicated].slice(0, MAX_ALERTS_HISTORY);
    });
  }

  private parseJson<T>(raw: string): T | null {
    try {
      return JSON.parse(raw) as T;
    } catch {
      return null;
    }
  }

  private clearReconnectTimer(): void {
    if (this.reconnectTimer !== null) {
      clearTimeout(this.reconnectTimer);
      this.reconnectTimer = null;
    }
  }

  private closeEventSource(): void {
    if (!this.eventSource) {
      return;
    }

    const source = this.eventSource;
    if (this.onOpenHandler) {
      source.removeEventListener('open', this.onOpenHandler);
    }
    if (this.onErrorHandler) {
      source.removeEventListener('error', this.onErrorHandler);
    }
    if (this.onTelemetryHandler) {
      source.removeEventListener(SSE_EVENT_NAMES.TELEMETRY, this.onTelemetryHandler);
    }
    if (this.onWarningHandler) {
      source.removeEventListener(SSE_EVENT_NAMES.WARNING, this.onWarningHandler);
    }
    if (this.onAlertHandler) {
      source.removeEventListener(SSE_EVENT_NAMES.ALERT, this.onAlertHandler);
    }

    source.close();
    this.eventSource = null;
    this.onOpenHandler = null;
    this.onErrorHandler = null;
    this.onTelemetryHandler = null;
    this.onWarningHandler = null;
    this.onAlertHandler = null;
  }
}
