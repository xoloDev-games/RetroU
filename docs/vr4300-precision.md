# RC64-F06 · Precisión del VR4300

La primera corrección cubre la entrada a una excepción general. Cuando Status.EXL
ya está activo, el manejador conserva EPC y Cause.BD de la excepción original.
Cuando EXL está desactivado, EPC guarda la dirección de la instrucción que falló
o la del salto anterior si la instrucción estaba en el delay slot. Referencia:
manual del VR4300 de NEC, secciones 6.3.6 y 6.3.7.

La prueba de host enlaza el manejador real de exception.c y suministra el estado
mínimo del procesador. Antes del cambio falla la comprobación de EPC en una
excepción anidada. Después pasan los cinco casos de EXL y delay slots. RetroU64
compila con el cambio para Wii U. La prueba de host no ejecuta código del
dynarec PowerPC ni valida el temporizador del hardware.

Por comprobar en Wii U: arrancar una ROM conocida con la WUHB de esta fase y
comprobar que permite jugar y volver a la biblioteca. Las pruebas dirigidas de
CPU en consola y la comparación intérprete/dynarec quedan abiertas. Este cambio
cubre exception_general. El camino de relleno de TLB se auditará por separado,
junto con las demás instrucciones y registros de RC64-F06.
