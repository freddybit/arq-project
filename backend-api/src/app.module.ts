import { Module } from '@nestjs/common';
import { ConfigController } from './controllers/config.controller';
import { EventsController } from './controllers/events.controller';
import { TelemetryController } from './controllers/telemetry.controller';
import { EventsService } from './services/events.service';
import { StateStoreService } from './services/state-store.service';
import { TelemetryService } from './services/telemetry.service';

@Module({
  imports: [],
  controllers: [TelemetryController, ConfigController, EventsController],
  providers: [StateStoreService, EventsService, TelemetryService],
})
export class AppModule {}
