import { Injectable } from '@nestjs/common';
import {
  AlertReason,
  AlertRecord,
  SystemStatus,
  TelemetryRecord,
} from '../models/alert.model';
import { ThresholdConfig } from '../models/config.model';
import { TelemetryDto } from '../models/dto/telemetry.dto';
import { UpdateConfigDto } from '../models/dto/update-config.dto';
import {
  SystemStateResponse,
  TelemetryIngestionResult,
} from '../models/state.model';
import { EventsService } from './events.service';
import { StateStoreService } from './state-store.service';

@Injectable()
export class TelemetryService {
  constructor(
    private readonly stateStore: StateStoreService,
    private readonly eventsService: EventsService,
  ) {}

  processTelemetry(dto: TelemetryDto): TelemetryIngestionResult {
    const telemetry: TelemetryRecord = {
      distanceCm: dto.distanceCm,
      gyroX: dto.gyroX,
      gyroY: dto.gyroY,
      gyroZ: dto.gyroZ,
      estimatedTiltDeg: dto.estimatedTiltDeg,
      emergencyBrake: dto.emergencyBrake,
      timestamp: dto.timestamp,
    };

    const receivedAt = new Date().toISOString();
    const config = this.stateStore.getConfig();
    const evaluation = this.evaluateTelemetry(telemetry, config);

    this.stateStore.setLatestTelemetry(telemetry, evaluation.status);

    this.eventsService.emit('telemetry', {
      status: evaluation.status,
      receivedAt,
      ...telemetry,
    });

    let alert: AlertRecord | null = null;
    if (evaluation.status === 'ALERT' || evaluation.status === 'WARNING') {
      const type = evaluation.status === 'ALERT' ? 'alert' : 'warning';
      alert = this.stateStore.addAlert({
        type,
        severity: evaluation.status,
        reasons: evaluation.reasons,
        message: evaluation.message,
        timestamp: telemetry.timestamp,
        receivedAt,
        telemetry,
      });

      this.eventsService.emit(type, alert);
    }

    return {
      status: evaluation.status,
      telemetry,
      alert,
    };
  }

  getState(): SystemStateResponse {
    return this.stateStore.getState();
  }

  getConfig(): ThresholdConfig {
    return this.stateStore.getConfig();
  }

  updateConfig(dto: UpdateConfigDto): ThresholdConfig {
    return this.stateStore.updateConfig(dto);
  }

  private evaluateTelemetry(
    telemetry: TelemetryRecord,
    config: ThresholdConfig,
  ): { status: SystemStatus; reasons: AlertReason[]; message: string } {
    const absTiltDeg = Math.abs(telemetry.estimatedTiltDeg);
    const peakGyroDps = Math.max(
      Math.abs(telemetry.gyroX),
      Math.abs(telemetry.gyroY),
      Math.abs(telemetry.gyroZ),
    );

    const criticalReasons: AlertReason[] = [];
    if (telemetry.emergencyBrake) {
      criticalReasons.push('EMERGENCY_BRAKE');
    }
    if (absTiltDeg >= config.alertThresholdDeg) {
      criticalReasons.push('CRITICAL_TILT');
    }
    if (peakGyroDps >= config.gyroSpikeThreshold) {
      criticalReasons.push('GYRO_SPIKE');
    }

    if (criticalReasons.length > 0) {
      return {
        status: 'ALERT',
        reasons: criticalReasons,
        message: this.buildAlertMessage(
          criticalReasons,
          telemetry,
          absTiltDeg,
          peakGyroDps,
          config,
        ),
      };
    }

    if (absTiltDeg >= config.warningThresholdDeg) {
      const warningReasons: AlertReason[] = ['WARNING_TILT'];
      return {
        status: 'WARNING',
        reasons: warningReasons,
        message: this.buildAlertMessage(
          warningReasons,
          telemetry,
          absTiltDeg,
          peakGyroDps,
          config,
        ),
      };
    }

    return {
      status: 'OK',
      reasons: [],
      message: 'Operación normal',
    };
  }

  private buildAlertMessage(
    reasons: AlertReason[],
    telemetry: TelemetryRecord,
    absTiltDeg: number,
    peakGyroDps: number,
    config: ThresholdConfig,
  ): string {
    const parts: string[] = [];
    for (const reason of reasons) {
      switch (reason) {
        case 'EMERGENCY_BRAKE':
          parts.push(
            `Freno autónomo de emergencia activado (${telemetry.distanceCm.toFixed(1)} cm)`,
          );
          break;
        case 'CRITICAL_TILT':
          parts.push(
            `Inclinación crítica ${absTiltDeg.toFixed(1)}° >= ${config.alertThresholdDeg.toFixed(1)}°`,
          );
          break;
        case 'GYRO_SPIKE':
          parts.push(
            `Pico angular brusco ${peakGyroDps.toFixed(1)}°/s >= ${config.gyroSpikeThreshold.toFixed(1)}°/s`,
          );
          break;
        case 'WARNING_TILT':
          parts.push(
            `Inclinación preventiva ${absTiltDeg.toFixed(1)}° >= ${config.warningThresholdDeg.toFixed(1)}°`,
          );
          break;
      }
    }
    return parts.join(' | ');
  }
}
