import { Component, computed, input, output } from '@angular/core';

@Component({
  selector: 'app-number-field',
  standalone: true,
  templateUrl: './number-field.component.html',
  styleUrl: './number-field.component.css',
})
export class NumberFieldComponent {
  readonly fieldId = input.required<string>();
  readonly label = input.required<string>();
  readonly unit = input<string>('');
  readonly hint = input<string>('');
  readonly value = input.required<number>();
  readonly min = input<number>(0);
  readonly max = input<number>(100);
  readonly step = input<number>(0.5);
  readonly disabled = input<boolean>(false);
  readonly hasError = input<boolean>(false);

  readonly valueChange = output<number>();

  readonly displayValue = computed(() => {
    const current = this.value();
    return Number.isFinite(current) ? String(current) : '';
  });

  onInput(event: Event): void {
    const target = event.target as HTMLInputElement;
    const parsed = target.value === '' ? Number.NaN : Number(target.value);
    this.valueChange.emit(parsed);
  }
}
