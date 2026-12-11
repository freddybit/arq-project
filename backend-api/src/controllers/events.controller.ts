import { Controller, MessageEvent, Req, Sse } from '@nestjs/common';
import { Request } from 'express';
import { Observable } from 'rxjs';
import { EventsService } from '../services/events.service';

@Controller('events')
export class EventsController {
  constructor(private readonly eventsService: EventsService) {}

  @Sse('stream')
  stream(@Req() req: Request): Observable<MessageEvent> {
    const clientDisconnect$ = new Observable<void>((subscriber) => {
      const onClose = () => {
        subscriber.next();
        subscriber.complete();
      };

      req.once('close', onClose);

      return () => {
        req.off('close', onClose);
      };
    });

    return this.eventsService.createClientStream(clientDisconnect$);
  }
}
