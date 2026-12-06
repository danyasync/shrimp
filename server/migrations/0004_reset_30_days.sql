-- Convert existing 24-hour self-service reset deadlines to 30 days.
-- Zero denotes no self-service cooldown (including an administrator override).
UPDATE licenses
SET
    reset_after = reset_after + 29 * 86400
WHERE
    reset_after > 0
    AND EXISTS (
        SELECT
            1
        FROM
            audit
        WHERE
            audit.license_id = licenses.id
            AND audit.event = 'device_reset'
            AND audit.created_at = licenses.reset_after - 86400
    );
