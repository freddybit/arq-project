import { Body, Controller, Get, HttpCode, HttpStatus, Post } from '@nestjs/common';
import { TelemetryDto } from '../models/dto/telemetry.dto';
import {
  SystemStateResponse,
  TelemetryIngestionResult,
} from '../models/state.model';
import { TelemetryService } from '../services/telemetry.service';

@Controller()
export class TelemetryController {
  constructor(private readonly telemetryService: TelemetryService) {}

  @Post('telemetry')
  @HttpCode(HttpStatus.OK)
  ingestTelemetry(@Body() dto: TelemetryDto): TelemetryIngestionResult {
    return this.telemetryService.processTelemetry(dto);
  }

  @Get('state')
  getState(): SystemStateResponse {
    return this.telemetryService.getState();
  }
}
