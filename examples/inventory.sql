-- Run against a new database. Prices are in cents.
BEGIN IMMEDIATE;
CREATE TABLE stock(item TEXT PRIMARY KEY, quantity INTEGER CHECK(quantity>=0), price INTEGER);
INSERT INTO stock VALUES ('pencil',12,50),('notebook',6,325),('eraser',8,75);
SAVEPOINT sale;
UPDATE stock SET quantity=quantity-2 WHERE item='notebook';
ROLLBACK TO sale;
RELEASE sale;
UPDATE stock SET quantity=quantity-1 WHERE item='pencil';
COMMIT;
SELECT item,quantity,printf('$%.2f',quantity*price/100.0) FROM stock ORDER BY item;
SELECT 'total',sum(quantity),printf('$%.2f',sum(quantity*price)/100.0) FROM stock;
