import { BadRequestException, Injectable } from '@nestjs/common';
import { AlertRecord, SystemStatus, TelemetryRecord } from '../models/alert.model';
import {
  DEFAULT_THRESHOLD_CONFIG,
  ThresholdConfig,
} from '../models/config.model';
import { UpdateConfigDto } from '../models/dto/update-config.dto';
import {
  MAX_ALERTS_HISTORY,
  SystemStateResponse,
} from '../models/state.model';

@Injectable()
export class StateStoreService {
  private latestTelemetry: TelemetryRecord | null = null;
  private currentStatus: SystemStatus = 'OK';
  private config: ThresholdConfig = { ...DEFAULT_THRESHOLD_CONFIG };

  private readonly alertBuffer: Array<AlertRecord | undefined> = new Array(
    MAX_ALERTS_HISTORY,
  );
  private alertWriteIndex = 0;
  private alertCount = 0;
  private nextAlertId = 1;

  setLatestTelemetry(telemetry: TelemetryRecord, status: SystemStatus): void {
    this.latestTelemetry = { ...telemetry };
    this.currentStatus = status;
  }

  addAlert(input: Omit<AlertRecord, 'id'>): AlertRecord {
    const record: AlertRecord = {
      id: this.nextAlertId++,
      type: input.type,
      severity: input.severity,
      reasons: [...input.reasons],
      message: input.message,
      timestamp: input.timestamp,
      receivedAt: input.receivedAt,
      telemetry: { ...input.telemetry },
    };

    this.alertBuffer[this.alertWriteIndex] = record;
    this.alertWriteIndex = (this.alertWriteIndex + 1) % MAX_ALERTS_HISTORY;
    if (this.alertCount < MAX_ALERTS_HISTORY) {
      this.alertCount += 1;
    }

    return this.cloneAlert(record);
  }

  getAlerts(): AlertRecord[] {
    const result: AlertRecord[] = [];
    for (let i = 0; i < this.alertCount; i += 1) {
      const idx =
        (this.alertWriteIndex - 1 - i + MAX_ALERTS_HISTORY) %
        MAX_ALERTS_HISTORY;
      const item = this.alertBuffer[idx];
      if (item) {
        result.push(this.cloneAlert(item));
      }
    }
    return result;
  }

  getConfig(): ThresholdConfig {
    return { ...this.config };
  }

  updateConfig(partial: UpdateConfigDto): ThresholdConfig {
    const candidate: ThresholdConfig = {
      warningThresholdDeg:
        partial.warningThresholdDeg ?? this.config.warningThresholdDeg,
      alertThresholdDeg:
        partial.alertThresholdDeg ?? this.config.alertThresholdDeg,
      gyroSpikeThreshold:
        partial.gyroSpikeThreshold ?? this.config.gyroSpikeThreshold,
    };

    if (candidate.warningThresholdDeg >= candidate.alertThresholdDeg) {
      throw new BadRequestException(
        'warningThresholdDeg debe ser estrictamente menor que alertThresholdDeg',
      );
    }

    this.config = candidate;
    return { ...this.config };
  }

  getState(): SystemStateResponse {
    return {
      status: this.currentStatus,
      latestTelemetry: this.latestTelemetry
        ? { ...this.latestTelemetry }
        : null,
      alerts: this.getAlerts(),
      config: this.getConfig(),
      alertCount: this.alertCount,
      maxAlerts: MAX_ALERTS_HISTORY,
    };
  }

  private cloneAlert(record: AlertRecord): AlertRecord {
    return {
      ...record,
      reasons: [...record.reasons],
      telemetry: { ...record.telemetry },
    };
  }
}
