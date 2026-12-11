import { Body, Controller, Get, Patch } from '@nestjs/common';
import { ThresholdConfig } from '../models/config.model';
import { UpdateConfigDto } from '../models/dto/update-config.dto';
import { TelemetryService } from '../services/telemetry.service';

@Controller('config')
export class ConfigController {
  constructor(private readonly telemetryService: TelemetryService) {}

  @Get()
  getConfig(): ThresholdConfig {
    return this.telemetryService.getConfig();
  }

  @Patch()
  updateConfig(@Body() dto: UpdateConfigDto): ThresholdConfig {
    return this.telemetryService.updateConfig(dto);
  }
}
