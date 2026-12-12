import { IsNumber, IsOptional, Max, Min } from 'class-validator';

export class UpdateConfigDto {
  @IsOptional()
  @IsNumber({ allowNaN: false, allowInfinity: false })
  @Min(1)
  @Max(90)
  warningThresholdDeg?: number;

  @IsOptional()
  @IsNumber({ allowNaN: false, allowInfinity: false })
  @Min(1)
  @Max(90)
  alertThresholdDeg?: number;

  @IsOptional()
  @IsNumber({ allowNaN: false, allowInfinity: false })
  @Min(1)
  @Max(2000)
  gyroSpikeThreshold?: number;
}
