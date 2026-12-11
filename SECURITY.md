# Seguridad de las descargas / Download security

## Aviso v3.692
Se ha comunicado un bloqueo de Chrome Safe Browsing para el ZIP completo. No se ha establecido la causa. No se recomienda ejecutar la descarga bloqueada hasta esclarecer el aviso. La auditoria conserva los ZIP publicados y comprueba sus SHA-256 exactos, sin cambiar nombre ni contenido. No se solicita desactivar protecciones.

## Controles de publicacion
- BrowEdit3 v3.639: revision 003370cfbdb712662bba7948c54e95d26c19d4a9. BugTrap-x64.dll procede de esa revision (blob 068304f17e5db6e0e7691ae1c906cbe9294f5452); no se ha verificado su seguridad por el mero hecho de fijar la revision.
- libwebp: v1.6.0, revision fijada en el workflow.
- Se verifica SHA-256 de los ZIP, se extraen sin ejecutar los archivos, se registra el hash de cada miembro y se analizan tanto los ZIP como sus contenidos con ClamAV actualizado. Cualquier deteccion o fallo del analisis impide publicar.
- Las versiones publicadas no se reemplazan automaticamente. Solo se publican los mismos bytes que pasaron el analisis. Un resultado sin detecciones no equivale a una certificacion de seguridad.
- Las versiones actuales no tienen firma Authenticode de HikariRO. No se presenta la aplicacion como firmada.

## Firma y revision
Antes de solicitar SignPath Foundation se debe confirmar la licencia OSI aplicable a todo el proyecto, la elegibilidad de la modificacion de BrowEdit, las dependencias, la politica de privacidad (incluido BugTrap) y los responsables de firma con MFA. No se afirma que SignPath haya aprobado el proyecto. El propietario debe confirmar y completar la solicitud. Una firma valida no garantiza que Chrome retire un bloqueo.

Si los resultados y la revision de codigo permiten sospechar un falso positivo, presentar la evidencia exacta (URL original, SHA-256, version, commit y resultados de analisis) al proveedor de seguridad por sus canales oficiales. No alterar o volver a empaquetar el ejecutable para evitar una deteccion.

- https://developers.google.com/search/docs/monitor-debug/security/malware
- https://signpath.org/terms
- https://www.microsoft.com/en-us/wdsi/filesubmission
