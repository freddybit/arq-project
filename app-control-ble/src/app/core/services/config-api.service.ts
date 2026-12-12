import { HttpClient, HttpErrorResponse } from '@angular/common/http';
import { Injectable, inject, signal } from '@angular/core';
import { firstValueFrom } from 'rxjs';
import { environment } from '../../../environments/environment';
import { CONFIG_ENDPOINT } from '../constants/contracts.constants';
import {
  DEFAULT_THRESHOLD_CONFIG,
  PartialThresholdConfig,
  ThresholdConfig,
} from '../models/threshold-config.model';

@Injectable({
  providedIn: 'root',
})
export class ConfigApiService {
  private readonly http = inject(HttpClient);
  private readonly endpointUrl = `${environment.apiBaseUrl}${CONFIG_ENDPOINT}`;

  private readonly configSignal = signal<ThresholdConfig>({ ...DEFAULT_THRESHOLD_CONFIG });
  private readonly isLoadingSignal = signal<boolean>(false);
  private readonly isSavingSignal = signal<boolean>(false);
  private readonly errorSignal = signal<string | null>(null);
  private readonly lastSavedAtSignal = signal<number | null>(null);
  private readonly isSyncedSignal = signal<boolean>(false);

  readonly config = this.configSignal.asReadonly();
  readonly isLoading = this.isLoadingSignal.asReadonly();
  readonly isSaving = this.isSavingSignal.asReadonly();
  readonly error = this.errorSignal.asReadonly();
  readonly lastSavedAt = this.lastSavedAtSignal.asReadonly();
  readonly isSynced = this.isSyncedSignal.asReadonly();

  async loadConfig(): Promise<ThresholdConfig | null> {
    this.isLoadingSignal.set(true);
    this.errorSignal.set(null);

    try {
      const remoteConfig = await firstValueFrom(
        this.http.get<ThresholdConfig>(this.endpointUrl),
      );
      const normalized = this.normalizeConfig(remoteConfig);
      this.configSignal.set(normalized);
      this.isSyncedSignal.set(true);
      return normalized;
    } catch (error: unknown) {
      this.isSyncedSignal.set(false);
      this.errorSignal.set(this.extractHttpError(error, 'cargar la configuración'));
      return null;
    } finally {
      this.isLoadingSignal.set(false);
    }
  }

  async updateConfig(payload: PartialThresholdConfig): Promise<ThresholdConfig | null> {
    const sanitized = this.buildSanitizedPatch(payload);
    if (Object.keys(sanitized).length === 0) {
      this.errorSignal.set('No hay valores numéricos válidos para actualizar.');
      return null;
    }

    this.isSavingSignal.set(true);
    this.errorSignal.set(null);

    try {
      const updated = await firstValueFrom(
        this.http.patch<ThresholdConfig>(this.endpointUrl, sanitized),
      );
      const normalized = this.normalizeConfig(updated);
      this.configSignal.set(normalized);
      this.isSyncedSignal.set(true);
      this.lastSavedAtSignal.set(Date.now());
      return normalized;
    } catch (error: unknown) {
      this.errorSignal.set(this.extractHttpError(error, 'guardar los umbrales'));
      return null;
    } finally {
      this.isSavingSignal.set(false);
    }
  }

  clearError(): void {
    this.errorSignal.set(null);
  }

  private buildSanitizedPatch(payload: PartialThresholdConfig): PartialThresholdConfig {
    const patch: PartialThresholdConfig = {};

    if (
      typeof payload.warningThresholdDeg === 'number' &&
      Number.isFinite(payload.warningThresholdDeg)
    ) {
      patch.warningThresholdDeg = payload.warningThresholdDeg;
    }

    if (
      typeof payload.alertThresholdDeg === 'number' &&
      Number.isFinite(payload.alertThresholdDeg)
    ) {
      patch.alertThresholdDeg = payload.alertThresholdDeg;
    }

    if (
      typeof payload.gyroSpikeThreshold === 'number' &&
      Number.isFinite(payload.gyroSpikeThreshold)
    ) {
      patch.gyroSpikeThreshold = payload.gyroSpikeThreshold;
    }

    return patch;
  }

  private normalizeConfig(raw: ThresholdConfig): ThresholdConfig {
    return {
      warningThresholdDeg: Number(raw.warningThresholdDeg),
      alertThresholdDeg: Number(raw.alertThresholdDeg),
      gyroSpikeThreshold: Number(raw.gyroSpikeThreshold),
    };
  }

  private extractHttpError(error: unknown, action: string): string {
    if (error instanceof HttpErrorResponse) {
      if (error.status === 0) {
        return `Backend inaccesible (${environment.apiBaseUrl}). Verifica que backend-api esté ejecutándose.`;
      }

      const body = error.error as { message?: string | string[] } | string | null;
      if (body && typeof body === 'object' && 'message' in body && body.message) {
        return Array.isArray(body.message) ? body.message.join(' · ') : body.message;
      }

      if (typeof body === 'string' && body.trim().length > 0) {
        return body;
      }

      return `Error HTTP ${error.status} al ${action}.`;
    }

    if (error instanceof Error) {
      return error.message;
    }

    return `Error inesperado al ${action}.`;
  }
}
