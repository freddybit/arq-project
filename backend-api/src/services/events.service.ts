import {
  Injectable,
  Logger,
  MessageEvent,
  OnModuleDestroy,
} from '@nestjs/common';
import { Observable, Subject, defer, finalize, merge, takeUntil } from 'rxjs';
import {
  AlertSsePayload,
  SseEventType,
  TelemetrySsePayload,
} from '../models/sse-event.model';

@Injectable()
export class EventsService implements OnModuleDestroy {
  private readonly logger = new Logger(EventsService.name);
  private readonly eventSubject = new Subject<MessageEvent>();
  private readonly destroy$ = new Subject<void>();

  private eventSequence = 0;
  private activeClients = 0;

  emit(
    type: SseEventType,
    data: TelemetrySsePayload | AlertSsePayload,
  ): void {
    this.eventSubject.next({
      id: String(++this.eventSequence),
      type,
      data,
    });
  }

  createClientStream(
    clientDisconnect$: Observable<void>,
  ): Observable<MessageEvent> {
    return defer(() => {
      this.activeClients += 1;
      this.logger.debug(
        `Cliente SSE conectado (activos: ${this.activeClients})`,
      );

      return this.eventSubject.asObservable().pipe(
        takeUntil(merge(clientDisconnect$, this.destroy$)),
        finalize(() => {
          this.activeClients = Math.max(0, this.activeClients - 1);
          this.logger.debug(
            `Cliente SSE desconectado (activos: ${this.activeClients})`,
          );
        }),
      );
    });
  }

  onModuleDestroy(): void {
    this.destroy$.next();
    this.destroy$.complete();
    this.eventSubject.complete();
  }
}
