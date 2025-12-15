import java.io.BufferedReader;
import java.io.FileReader;
import java.io.IOException;

/**
 * Java Implementation
 * BufferedReader with split()
 */
public class Sum {
    public static void main(String[] args) {
        if (args.length != 1) {
            System.err.println("Usage: java Sum <filename>");
            System.exit(1);
        }

        long totalIn = 0;
        long totalOut = 0;

        try (BufferedReader reader = new BufferedReader(new FileReader(args[0]))) {
            String line;
            while ((line = reader.readLine()) != null) {
                String[] parts = line.split(" ");
                totalIn += Long.parseLong(parts[0]);
                totalOut += Long.parseLong(parts[1]);
            }
        } catch (IOException e) {
            System.err.println("Error reading file: " + e.getMessage());
            System.exit(1);
        }

        System.out.println(totalIn + " " + totalOut);
    }
}
