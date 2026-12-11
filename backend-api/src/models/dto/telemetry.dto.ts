import { IsBoolean, IsNumber, Max, Min } from 'class-validator';

export class TelemetryDto {
  @IsNumber({ allowNaN: false, allowInfinity: false })
  @Min(0)
  @Max(1000)
  distanceCm!: number;

  @IsNumber({ allowNaN: false, allowInfinity: false })
  @Min(-2000)
  @Max(2000)
  gyroX!: number;

  @IsNumber({ allowNaN: false, allowInfinity: false })
  @Min(-2000)
  @Max(2000)
  gyroY!: number;

  @IsNumber({ allowNaN: false, allowInfinity: false })
  @Min(-2000)
  @Max(2000)
  gyroZ!: number;

  @IsNumber({ allowNaN: false, allowInfinity: false })
  @Min(-180)
  @Max(180)
  estimatedTiltDeg!: number;

  @IsBoolean()
  emergencyBrake!: boolean;

  @IsNumber({ allowNaN: false, allowInfinity: false })
  @Min(0)
  timestamp!: number;
}
