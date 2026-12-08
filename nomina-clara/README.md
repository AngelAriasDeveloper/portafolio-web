# Nómina Clara · México

Aplicación de escritorio en Python para estimar el pago de un periodo según horas trabajadas, horas extra, otros ingresos y deducciones ingresadas. Incluye la tarifa ISR oficial 2026 por frecuencia semanal, quincenal o mensual y los salarios mínimos generales 2026 por zona.

## Requisitos

- Python 3.10 o posterior
- Tkinter (normalmente incluido en Python para Windows)

## Abrir

En Windows, abre PowerShell en esta carpeta y ejecuta:

```powershell
python nomina_mx.py
```

## Qué calcula

- Salario ordinario por horas.
- Horas extra: primeras 9 de la semana al doble y las excedentes al triple.
- ISR estimado con las tarifas de retención 2026 del Anexo 8 de la RMF, según frecuencia de pago.
- Descuentos libres y retención IMSS capturados por quien usa la aplicación.
- Neto estimado y avisos orientativos sobre horas extra y salario mínimo.

## Referencias oficiales

- [SAT/DOF · Anexo 8 de la RMF para 2026, tarifas ISR](https://sidof.segob.gob.mx/notas/docFuente/5777219)
- [CONASAMI · Salarios mínimos 2026](https://www.gob.mx/conasami/es/articulos/se-publican-en-el-diario-oficial-de-la-federacion-los-salarios-minimos-vigentes-a-partir-del-1-de-enero-de-2026)
- [Cámara de Diputados · Ley Federal del Trabajo, artículos 66–68](https://portalhcd.diputados.gob.mx/LeyesBiblio/PortalWeb/Leyes/Vigentes/PDF/125_230421.pdf)
- [SAT · Artículo 96 de la Ley del ISR](https://wwwmat.sat.gob.mx/articulo/36534/articulo-96)

## Alcance

Es una estimación, no un sistema de nómina fiscal. No genera CFDI, no calcula subsidio al empleo, vacaciones, aguinaldo, prima dominical, salario base de cotización ni cuotas IMSS. La cuota obrera del IMSS depende de la integración salarial y de datos del trabajador; captura el importe que corresponda según nómina/SUA. La tarifa ISR se aplica al bruto ingresado sin cálculos de exenciones, subsidios, acumulados u otros ajustes. Verifica los datos con el área de nómina o un profesional antes de usar los importes para pagos reales.
