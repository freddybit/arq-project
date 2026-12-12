import { Component, OnInit, computed, effect, inject, signal } from '@angular/core';
import {
  DEFAULT_THRESHOLD_CONFIG,
  THRESHOLD_LIMITS,
} from '../../../../core/models/threshold-config.model';
import { ConfigApiService } from '../../../../core/services/config-api.service';
import { ActionButtonComponent } from '../../../../shared/ui/atoms/action-button/action-button.component';
import { NumberFieldComponent } from '../../../../shared/ui/atoms/number-field/number-field.component';
import { StatusBadgeComponent } from '../../../../shared/ui/atoms/status-badge/status-badge.component';
import { AlertBannerComponent } from '../../../../shared/ui/molecules/alert-banner/alert-banner.component';

@Component({
  selector: 'app-threshold-config-panel',
  standalone: true,
  imports: [
    NumberFieldComponent,
    ActionButtonComponent,
    StatusBadgeComponent,
    AlertBannerComponent,
  ],
  templateUrl: './threshold-config-panel.component.html',
  styleUrl: './threshold-config-panel.component.css',
})
export class ThresholdConfigPanelComponent implements OnInit {
  readonly configApi = inject(ConfigApiService);
  readonly limits = THRESHOLD_LIMITS;

  readonly warningDeg = signal<number>(DEFAULT_THRESHOLD_CONFIG.warningThresholdDeg);
  readonly alertDeg = signal<number>(DEFAULT_THRESHOLD_CONFIG.alertThresholdDeg);
  readonly gyroSpike = signal<number>(DEFAULT_THRESHOLD_CONFIG.gyroSpikeThreshold);
  readonly isDirty = signal<boolean>(false);

  readonly warningInvalid = computed(() => {
    const val = this.warningDeg();
    return (
      !Number.isFinite(val) ||
      val < THRESHOLD_LIMITS.MIN_ANGLE_DEG ||
      val > THRESHOLD_LIMITS.MAX_ANGLE_DEG
    );
  });

  readonly alertInvalid = computed(() => {
    const val = this.alertDeg();
    return (
      !Number.isFinite(val) ||
      val < THRESHOLD_LIMITS.MIN_ANGLE_DEG ||
      val > THRESHOLD_LIMITS.MAX_ANGLE_DEG
    );
  });

  readonly orderInvalid = computed(() => {
    const warning = this.warningDeg();
    const alert = this.alertDeg();
    return Number.isFinite(warning) && Number.isFinite(alert) && warning >= alert;
  });

  readonly gyroInvalid = computed(() => {
    const val = this.gyroSpike();
    return (
      !Number.isFinite(val) ||
      val < THRESHOLD_LIMITS.MIN_GYRO_SPIKE ||
      val > THRESHOLD_LIMITS.MAX_GYRO_SPIKE
    );
  });

  readonly validationMessages = computed<string[]>(() => {
    const errors: string[] = [];

    if (this.warningInvalid()) {
      errors.push(
        `warningThresholdDeg debe estar entre ${THRESHOLD_LIMITS.MIN_ANGLE_DEG}° y ${THRESHOLD_LIMITS.MAX_ANGLE_DEG}°.`,
      );
    }

    if (this.alertInvalid()) {
      errors.push(
        `alertThresholdDeg debe estar entre ${THRESHOLD_LIMITS.MIN_ANGLE_DEG}° y ${THRESHOLD_LIMITS.MAX_ANGLE_DEG}°.`,
      );
    }

    if (this.orderInvalid()) {
      errors.push('warningThresholdDeg debe ser estrictamente menor que alertThresholdDeg.');
    }

    if (this.gyroInvalid()) {
      errors.push(
        `gyroSpikeThreshold debe estar entre ${THRESHOLD_LIMITS.MIN_GYRO_SPIKE} y ${THRESHOLD_LIMITS.MAX_GYRO_SPIKE} °/s.`,
      );
    }

    return errors;
  });

  readonly isValid = computed(() => this.validationMessages().length === 0);

  readonly formattedSavedTime = computed(() => {
    const ts = this.configApi.lastSavedAt();
    if (!ts) {
      return null;
    }
    return new Date(ts).toLocaleTimeString('es-CO', {
      hour12: false,
      hour: '2-digit',
      minute: '2-digit',
      second: '2-digit',
    });
  });

  constructor() {
    effect(() => {
      const remote = this.configApi.config();
      this.warningDeg.set(remote.warningThresholdDeg);
      this.alertDeg.set(remote.alertThresholdDeg);
      this.gyroSpike.set(remote.gyroSpikeThreshold);
      this.isDirty.set(false);
    });
  }

  ngOnInit(): void {
    void this.configApi.loadConfig();
  }

  onWarningChange(value: number): void {
    this.warningDeg.set(value);
    this.isDirty.set(true);
    this.configApi.clearError();
  }

  onAlertChange(value: number): void {
    this.alertDeg.set(value);
    this.isDirty.set(true);
    this.configApi.clearError();
  }

  onGyroSpikeChange(value: number): void {
    this.gyroSpike.set(value);
    this.isDirty.set(true);
    this.configApi.clearError();
  }

  onSave(event: Event): void {
    event.preventDefault();
    if (!this.isValid() || this.configApi.isSaving()) {
      return;
    }

    void this.configApi.updateConfig({
      warningThresholdDeg: this.warningDeg(),
      alertThresholdDeg: this.alertDeg(),
      gyroSpikeThreshold: this.gyroSpike(),
    });
  }

  onReload(): void {
    void this.configApi.loadConfig();
  }

  onRestoreDefaults(): void {
    this.warningDeg.set(DEFAULT_THRESHOLD_CONFIG.warningThresholdDeg);
    this.alertDeg.set(DEFAULT_THRESHOLD_CONFIG.alertThresholdDeg);
    this.gyroSpike.set(DEFAULT_THRESHOLD_CONFIG.gyroSpikeThreshold);
    this.isDirty.set(true);

    void this.configApi.updateConfig({ ...DEFAULT_THRESHOLD_CONFIG });
  }

  onDismissError(): void {
    this.configApi.clearError();
  }
}
